#!/usr/bin/perl
# Writes the hook tables that connect RB3Enhanced.dll to the recompiled game:
#
#   config/rb3e_functions.toml  the mod's placeholder functions, for codegen
#   rb3e_dll/rb3e_stubs.inc     one hook for each placeholder, built into the recompiled DLL
#   src/rb3e_sites.cpp          one hook for each place in the game that the mod patches
#
# Run it from the project root whenever RB3Enhanced.dll changes, with the source of the commit the
# DLL was built from. Perl comes with Git for Windows.
#
#   rexglue/win-amd64/bin/rexglue.exe -f codegen rb3dx_manifest.toml
#   perl tools/rb3e_gen.pl <path to the RB3Enhanced source>
#
# The -f makes codegen write its output even when the old placeholder addresses no longer fit.
use strict;
use warnings;

my $mod = shift or die "usage: perl tools/rb3e_gen.pl <RB3Enhanced source>\n";
my ($game_out, $dll_out) = ('generated/default', 'generated/rb3enhanced');

sub slurp { open(my $f, '<', $_[0]) or die "$_[0]: $!\n"; local $/; my $t = <$f>; $t =~ s/\r//g; $t }
sub spew { open(my $f, '>:raw', $_[0]) or die "$_[0]: $!\n"; print $f $_[1]; close $f; print "wrote $_[0]\n" }
sub list { my ($dir, $re) = @_; opendir(my $d, $dir) or die "$dir: $!\n"; map {"$dir/$_"} sort grep {/$re/} readdir $d }

# --- The placeholders -------------------------------------------------------------------------
# source/_functions.c defines each as "li r3, __LINE__", 8 bytes apart, so the number gives the name.
my (%stub_name, $n);
for (split /\n/, slurp("$mod/source/_functions.c")) {
  $n++;
  $stub_name{$n} = $1 if /^RB3E_STUB\((\w+)\)/;
}
my %found;
for my $file (list($dll_out, qr/recomp\.\d+\.cpp$/)) {
  my $address;
  for (split /\n/, slurp($file)) {
    if (/^DEFINE_REX_FUNC\(sub_([0-9A-F]{8})\)/) { $address = hex $1; $n = 0; next }
    next unless defined $address && m{^\t// };
    # Only the first instruction of a function counts.
    if (m{^\t// li r3,(\d+)\s*$}) { $found{$address} = $1 if $stub_name{$1} }
    undef $address;
  }
}
# Other small functions can start with such a number too. The placeholders are the run in which the
# numbers rise with the addresses, with gaps only where no code refers to one.
my (@run, @best);
for my $a (sort { $a <=> $b } keys %found) {
  @run = () if @run && ($a - $run[-1] > 0x80 || $found{$a} <= $found{$run[-1]});
  push @run, $a;
  @best = @run if @run > @best;
}
die "found no placeholders, run codegen first\n" if @best < 10;
my ($toml, $inc) = ('', '');
for (my $a = $best[0]; $a <= $best[-1]; $a += 8) {
  my $name = $found{$a} ? $stub_name{$found{$a}} : 'not called';
  $toml .= sprintf "0x%08X = { size = 0x8 }  # %s\n", $a, $name;
  $inc .= sprintf "RB3E_STUB(%08X)  // %s\n", $a, $name;
}
spew('config/rb3e_functions.toml', <<"T");
# The placeholder functions of RB3Enhanced.dll. Written by tools/rb3e_gen.pl, do not edit.
#
# The mod fills them in while it starts. Codegen cannot see where each one ends by itself.

[functions]
$toml
T
spew('rb3e_dll/rb3e_stubs.inc', "// Written by tools/rb3e_gen.pl, do not edit.\n$inc");

# --- The patched places in the game -----------------------------------------------------------
my %port;
for (split /\n/, slurp("$mod/include/ports_xbox360.h")) {
  $port{$1} = hex $2 if /^#define (PORT_\w+)\s+0x([0-9a-fA-F]+)/;
}
my %entry;
for (split /\n/, slurp("$game_out/rb3dx_init.cpp")) {
  $entry{hex $1} = 1 if /^\s*\{ 0x([0-9A-F]{8}), sub_/;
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
    $jump{$port{$name}} = $port{$value} if $kind eq 'POKE_B' && $value =~ /^PORT_/;
  }
}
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
spew('src/rb3e_sites.cpp', <<"T");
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
printf "%d placeholders, %d patched places\n", ($best[-1] - $best[0]) / 8 + 1, $i;
