#!/usr/bin/perl
# Connects RB3Enhanced.dll to the recompiled game. cmake/rb3enhanced.cmake runs it at configure.
#
#   perl tools/rb3e_gen.pl version <RB3Enhanced.dll>
#       Prints the version and the commit that the DLL says it was built from.
#
#   perl tools/rb3e_gen.pl tables <RB3Enhanced.dll> <default.xex> <RB3Enhanced source> <output folder>
#       Writes the hook tables. The source has to be the commit that the DLL was built from.
#         rb3e_functions.toml  the mod's placeholder functions, for codegen
#         rb3e_stubs.inc       one hook for each placeholder, built into the recompiled DLL
#         rb3e_sites.cpp       one hook for each place in the game that the mod patches
use strict;
use warnings;

sub slurp { open(my $f, '<', $_[0]) or die "$_[0]: $!\n"; local $/; my $t = <$f>; $t =~ s/\r//g; $t }
# Leaves a file alone when it is already right, so that nothing is compiled again.
sub spew {
  my ($path, $text) = @_;
  if (open(my $old, '<:raw', $path)) { local $/; return if (<$old> // '') eq $text }
  open(my $f, '>:raw', $path) or die "$path: $!\n";
  print $f $text;
  close $f or die "$path: $!\n";
}
sub list { my ($dir, $re) = @_; opendir(my $d, $dir) or die "$dir: $!\n"; map {"$dir/$_"} sort grep {/$re/} readdir $d }

# --- Reading an XEX ---------------------------------------------------------------------------

# Returns the load address and the memory image of an unencrypted XEX.
sub read_xex {
  my ($path) = @_;
  open(my $f, '<:raw', $path) or die "$path: $!\n";
  my $xex = do { local $/; <$f> };
  die "$path is not an XEX file\n" unless substr($xex, 0, 4) eq 'XEX2';
  my ($data, undef, $security, $count) = unpack 'N4', substr($xex, 8, 16);
  my %header = map { unpack 'N2', substr($xex, 24 + $_ * 8, 8) } 0 .. $count - 1;
  my $format = $header{0x3FF} or die "$path has no format header\n";
  my $base = $header{0x10201} // unpack 'N', substr($xex, $security + 0x110, 4);
  my ($size, $encryption, $compression) = unpack 'Nnn', substr($xex, $format, 8);
  die "$path is encrypted\n" if $encryption;

  return ($base, substr($xex, $data)) if $compression == 0;
  if ($compression == 1) {
    # Pairs of sizes: bytes from the file, then zeros that were left out.
    my $image = '';
    for (my $at = $format + 8; $at < $format + $size; $at += 8) {
      my ($bytes, $zeros) = unpack 'N2', substr($xex, $at, 8);
      $image .= substr($xex, $data, $bytes) . "\0" x $zeros;
      $data += $bytes;
    }
    return ($base, $image);
  }
  die "$path has the unknown compression $compression\n" unless $compression == 2;

  # LZX. Each block starts with the size and hash of the next one, and holds chunks of one frame.
  my ($window, $block) = unpack 'N2', substr($xex, $format + 8, 8);
  my @frames;
  while ($block) {
    my $next = unpack 'N', substr($xex, $data, 4);
    my $at = $data + 24;
    while (my $length = unpack 'n', substr($xex, $at, 2)) {
      push @frames, substr($xex, $at + 2, $length);
      $at += 2 + $length;
    }
    $data += $block;
    $block = $next;
  }
  return ($base, unpack_lzx(unpack('N', substr($xex, $security + 4, 4)), $window, @frames));
}

my ($input, $next_byte, $bits, $bit_count);

sub start_bits { ($input, $next_byte, $bits, $bit_count) = ($_[0] . "\0" x 16, 0, 0, 0) }

sub peek_bits {
  my ($count) = @_;
  while ($bit_count < $count) {
    die "the compressed data ends early\n" if $next_byte + 2 > length $input;
    $bits = $bits << 16 | unpack 'v', substr($input, $next_byte, 2);
    $next_byte += 2;
    $bit_count += 16;
  }
  return $bits >> ($bit_count - $count);
}

sub get_bits {
  my ($count) = @_;
  return 0 unless $count;
  my $value = peek_bits($count);
  $bit_count -= $count;
  $bits &= (1 << $bit_count) - 1;
  return $value;
}

# Huffman codes, as a map for each code length.
sub make_codes {
  my @codes;
  my $code = 0;
  for my $length (1 .. 16) {
    $_[$_] == $length and $codes[$length]{$code++} = $_ for 0 .. $#_;
    $code <<= 1;
  }
  return \@codes;
}

sub get_symbol {
  my ($codes) = @_;
  for my $length (1 .. 16) {
    my $symbol = $codes->[$length] ? $codes->[$length]{peek_bits($length)} : undef;
    next unless defined $symbol;
    get_bits($length);
    return $symbol;
  }
  die "the compressed data has a bad code\n";
}

# Updates the code lengths from $from up to $to. They are stored as differences.
sub read_lengths {
  my ($lengths, $from, $to) = @_;
  my $codes = make_codes(map { get_bits(4) } 1 .. 20);
  while ($from < $to) {
    my $symbol = get_symbol($codes);
    my ($repeat, $value) = (1, 0);
    if ($symbol == 17) { $repeat = 4 + get_bits(4) }
    elsif ($symbol == 18) { $repeat = 20 + get_bits(5) }
    else {
      if ($symbol == 19) { $repeat = 4 + get_bits(1); $symbol = get_symbol($codes) }
      $value = ($lengths->[$from] - $symbol) % 17;
    }
    $lengths->[$from++] = $value for 1 .. $repeat;
  }
}

sub unpack_lzx {
  my ($size, $window, @frames) = @_;
  my %slots = (15 => 30, 16 => 32, 17 => 34, 18 => 36, 19 => 38, 20 => 42, 21 => 50);
  my $slots = $slots{length(sprintf '%b', $window) - 1} or die "unknown LZX window $window\n";
  my (@extra, @base);
  my $position = 0;
  for my $slot (0 .. $slots - 1) {
    $extra[$slot] = $slot < 4 ? 0 : $slot < 38 ? ($slot >> 1) - 1 : 17;
    $base[$slot] = $position;
    $position += 1 << $extra[$slot];
  }
  my $main_count = 256 + $slots * 8;
  my @main_lengths = (0) x $main_count;
  my @length_lengths = (0) x 249;
  my @recent = (1, 1, 1);
  my ($out, $left, $type) = ('', 0, 0);
  my ($main, $length_codes, $aligned);
  for my $frame (0 .. $#frames) {
    start_bits($frames[$frame]);
    get_bits(16), get_bits(16) if $frame == 0 && get_bits(1);  # for x86 code only
    my $end = ($frame + 1) * 0x8000;
    $end = $size if $end > $size;
    while (length $out < $end) {
      if ($left <= 0) {
        $type = get_bits(3);
        $left = get_bits(24);
        die "unsupported LZX block type $type\n" unless $type == 1 || $type == 2;
        $aligned = make_codes(map { get_bits(3) } 1 .. 8) if $type == 2;
        read_lengths(\@main_lengths, 0, 256);
        read_lengths(\@main_lengths, 256, $main_count);
        $main = make_codes(@main_lengths);
        read_lengths(\@length_lengths, 0, 249);
        $length_codes = make_codes(@length_lengths);
      }
      my $symbol = get_symbol($main);
      if ($symbol < 256) {
        $out .= chr $symbol;
        $left--;
        next;
      }
      $symbol -= 256;
      my ($length, $slot) = ($symbol & 7, $symbol >> 3);
      $length += get_symbol($length_codes) if $length == 7;
      $length += 2;
      my $offset;
      if ($slot < 3) {
        $offset = $recent[$slot];
        @recent[0, $slot] = @recent[$slot, 0];
      } else {
        my $more = $extra[$slot];
        my $low = $type == 2 && $more >= 3 ? (get_bits($more - 3) << 3) + get_symbol($aligned)
                                           : get_bits($more);
        $offset = $base[$slot] + $low - 2;
        @recent = ($offset, @recent[0, 1]);
      }
      die "the compressed data is damaged\n" if $offset > length $out;
      $left -= $length;
      # The copy can overlap itself.
      if ($offset >= $length) { $out .= substr($out, -$offset, $length) }
      else { $out .= substr($out, -$offset, 1) for 1 .. $length }
    }
  }
  return $out;
}

# --- What to do -------------------------------------------------------------------------------

my $mode = shift // '';
if ($mode eq 'version' && @ARGV == 1) {
  my (undef, $image) = read_xex(@ARGV);
  # The mod logs "Loaded! Version <version> (<branch>-<commit><suffix>)".
  $image =~ /Loaded! Version ([\x21-\x7E]+) \(([\x21-\x7E]+)\)/
    or die "the DLL has no RB3Enhanced version\n";
  my ($version, $build) = ($1, $2);
  $build =~ /-([0-9a-f]{7,40})(?:-[\w-]+)?$/ or die "the DLL does not name its commit: $version ($build)\n";
  print "$version $1\n";
  exit;
}
die "usage: see the top of tools/rb3e_gen.pl\n" unless $mode eq 'tables' && @ARGV == 4;
my ($dll, $xex, $mod, $out_dir) = @ARGV;

# --- The placeholders -------------------------------------------------------------------------
# source/_functions.c defines each as "li r3, __LINE__" alone, 8 bytes apart in the DLL, so
# the number gives the name.
my (%stub_name, $n);
for (split /\n/, slurp("$mod/source/_functions.c")) {
  $n++;
  $stub_name{$n} = $1 if /^RB3E_STUB\((\w+)\)/;
}
my ($dll_base, $dll_image) = read_xex($dll);
my @words = unpack 'N*', $dll_image;
my (@run, @best);  # [address, number]
for (my $i = 0; $i < $#words; $i++) {
  next unless ($words[$i] & 0xFFFF0000) == 0x38600000 && !$words[$i + 1];
  my ($address, $number) = ($dll_base + $i * 4, $words[$i] & 0xFFFF);
  next unless $stub_name{$number};
  # The placeholders are the run in which the numbers rise with the addresses.
  @run = () if @run && ($address != $run[-1][0] + 8 || $number <= $run[-1][1]);
  push @run, [$address, $number];
  @best = @run if @run > @best;
}
die "found no placeholders in $dll\n" if @best < 10;
my ($toml, $inc) = ('', '');
for (@best) {
  my ($address, $name) = ($_->[0], $stub_name{$_->[1]});
  $toml .= sprintf "0x%08X = { size = 0x8 }  # %s\n", $address, $name;
  $inc .= sprintf "RB3E_STUB(%08X)  // %s\n", $address, $name;
}
spew("$out_dir/rb3e_functions.toml", <<"T");
# The placeholder functions of RB3Enhanced.dll. Written by tools/rb3e_gen.pl, do not edit.
#
# The mod fills them in while it starts. Codegen cannot see where each one ends by itself.

[functions]
$toml
T
spew("$out_dir/rb3e_stubs.inc", "// Written by tools/rb3e_gen.pl, do not edit.\n$inc");

# --- The patched places in the game -----------------------------------------------------------
my %port;
# Up to version 0.7, ports.h has the addresses of every console.
my $ports = -e "$mod/include/ports_xbox360.h" ? slurp("$mod/include/ports_xbox360.h")
  : slurp("$mod/include/ports.h") =~ /^#ifdef RB3E_XBOX\b(.*?)^#endif/ms ? $1
  : die "the mod's source has no Xbox 360 addresses\n";
for (split /\n/, $ports) {
  $port{$1} = hex $2 if /^#define (PORT_\w+)\s+0x([0-9a-fA-F]+)/;
}
# The starts of the game's functions: those in its exception table, and those it calls.
my %entry;
{
  my ($base, $image) = read_xex($xex);
  my $pe = unpack 'V', substr($image, 0x3C, 4);
  my ($table, $size) = unpack 'V2', substr($image, $pe + 24 + 96 + 3 * 8, 8);
  for (my $at = $table; $at < $table + $size; $at += 8) {
    $entry{unpack 'N', substr($image, $at, 4)} = 1;
  }
  my ($sections, $header) = (unpack('v', substr($image, $pe + 6, 2)), unpack('v', substr($image, $pe + 20, 2)));
  for my $section (0 .. $sections - 1) {
    my $at = $pe + 24 + $header + $section * 40;
    my ($length, $start) = unpack 'V2', substr($image, $at + 8, 8);
    next unless unpack('V', substr($image, $at + 36, 4)) & 0x20;  # code
    my $address = $base + $start;
    for my $word (unpack 'N*', substr($image, $start, $length)) {
      if (($word & 0xFC000003) == 0x48000001) {
        my $offset = $word & 0x03FFFFFC;
        $offset -= 0x04000000 if $offset & 0x02000000;
        $entry{$address + $offset} = 1;
      }
      $address += 4;
    }
  }
}
my %skip = map { $_ => 1 } (
  'PORT_MAINSEH',           # exception table of main(), which src/rb3dx_hooks.cpp replaces
  'PORT_APP_CALL',          # in main(), handled there
  'PORT_APP_RUN',           # in main(), and Deluxe has this change already
  'PORT_MULTIPLAYER_CRASH', # Deluxe has this change already
  'PORT_CHARACTER_CLOTHES_CHECK2', # second instruction of a function whose first is a site
);
my (%site, %jump);
for my $file (list("$mod/source", qr/\.c$/)) {
  next if $file =~ m{/(wii|FileWii)[^/]*$};
  for (split /\n/, slurp($file)) {
    next unless /^\s*(POKE_BL|POKE_B|POKE_32|HookFunction)\((PORT_\w+)(?:\s*\+\s*4)?,\s*(.*)\);/;
    my ($kind, $name, $value) = ($1, $2, $3);
    next unless $port{$name} && !$skip{$name};
    # Import thunks. The sign-in ones stay with src/xam_users.cpp, the SDK handles the key ones.
    next if ($port{$name} >> 16) == 0x82C4;
    $site{$port{$name}} = $name;
    # A return in place of the first instruction turns the function off.
    $entry{$port{$name}} = 1 if $kind eq 'POKE_32' && $value eq 'BLR';
    $jump{$port{$name}} = $port{$value} if $kind eq 'POKE_B' && $value =~ /^PORT_/;
  }
}
# This hook also holds a fix of this project, see src/rb3dx_hooks.cpp.
$site{0x8275D670} //= 'PORT_DATASET';
my ($table, $originals, $hooks, $i) = ('', '', '', 0);
for my $a (sort { $a <=> $b } keys %site) {
  my ($h, $name) = (sprintf('%08X', $a), $site{$a});
  $table .= "    {0x$h},  // $i $name\n";
  $hooks .= "\n// $name\n";
  if ($entry{$a}) {
    my $original = $h eq '8275D670' ? 'rb3dx_DataSetOriginal' : "__imp__sub_$h";
    $hooks .= "REX_EXTERN($original);\nREX_HOOK_RAW(sub_$h) {\n"
            . "  if (!rb3e::Enter(ctx, base, g_sites[$i])) $original(ctx, base);\n}\n";
    $originals .= "    case 0x$h: return $original;\n";
  } elsif ($name eq 'PORT_DATAINITFUNCS_TAIL') {
    # The last instruction of its function, a return. It stays, after the call.
    $hooks .= "REX_MIDASM_HOOK(rb3e_at_$h, (PPCContext& ctx)) {\n"
            . "  rb3e::CallBeforeReturn(ctx, g_sites[$i]);\n}\n"
            . "REX_MIDASM_AT(rb3e_at_$h, 0x$h, before, ctx);\n";
  } else {
    my $target = sprintf '%08X', $jump{$a} // $a + 4;
    my $step = $jump{$a} ? 'Changed' : 'Step';
    $hooks .= "REX_MIDASM_BRANCH(rb3e_at_$h, (PPCContext& ctx)) {\n"
            . "  return rb3e::$step(ctx, g_sites[$i]);\n}\n"
            . "REX_MIDASM_AT(rb3e_at_$h, 0x$h, before, 0x$target, ctx);\n";
  }
  $i++;
}
spew("$out_dir/rb3e_sites.cpp", <<"T");
// rb3dx - ReXGlue Recompiled Project
//
// The places in the game that RB3Enhanced patches. Written by tools/rb3e_gen.pl, do not edit.
// See src/rb3e.h for how they work.

#include "generated/default/rb3dx_funcs.h"

#include <rex/ppc/hook.h>
#include <rex/ppc/midasm.h>

#include "rb3e.h"

namespace {

constinit rb3e::Site g_sites[] = {
$table};

}  // namespace

std::span<rb3e::Site> rb3e::GetSites() { return g_sites; }
$hooks
::PPCFunc* rb3e::FindOriginal(u32 address) {
  switch (address) {
$originals    default: return nullptr;
  }
}
T
printf "%d placeholders, %d patched places\n", scalar @best, $i;
