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
    {0x822700E0},  // 0 PORT_RUNLOOP_SPARE
    {0x82270F40},  // 1 PORT_FASTSTART_CHECK
    {0x8228D03C},  // 2 PORT_STAGEKIT_EXISTS
    {0x8229A760},  // 3 PORT_BANDDIRECTOR_ENTER
    {0x8229D0A0},  // 4 PORT_OUTFIGCONFIG_COMPRESSTEXTURES
    {0x82335220},  // 5 PORT_BANDCHARDESC_MAKEOUTFITPATH
    {0x823EE7F8},  // 6 PORT_XNQOS_PROBE1
    {0x823EE800},  // 7 PORT_XNQOS_PROBE2
    {0x823EE80C},  // 8 PORT_XNQOS_PROBE3
    {0x823F6074},  // 9 PORT_AUD_PATCH_UNK
    {0x8240F04C},  // 10 PORT_RND_ENDWORLD_CALL
    {0x82416138},  // 11 PORT_RND_PREINIT
    {0x82418704},  // 12 PORT_VERTEX_READ_1
    {0x82418748},  // 13 PORT_VERTEX_READ_2
    {0x82426DD0},  // 14 PORT_RNDPROPANIMSETFRAME
    {0x824F7178},  // 15 PORT_RCG_POLL_LOGGEDIN
    {0x82510590},  // 16 PORT_SETSYSTEMLANGUAGE
    {0x82510CC8},  // 17 PORT_OPTIONSTR_DEFINE
    {0x825113A4},  // 18 PORT_SYSTEMINIT_BLANK
    {0x82516320},  // 19 PORT_SETDISKERROR
    {0x825173E0},  // 20 PORT_NEWFILE
    {0x8251FB40},  // 21 PORT_XBOXCONTENT_CONSTRUCTOR
    {0x82524DE0},  // 22 PORT_STAGEKIT_SET_STATE
    {0x82531F08},  // 23 PORT_JOYPADGETCACHEDXINPUTCAPS
    {0x8253B440},  // 24 PORT_MUSICLIBRARYMAT
    {0x82540450},  // 25 PORT_MUSICLIBRARYONUNLOAD
    {0x82542238},  // 26 PORT_MUSICLIBRARYONENTER
    {0x825451C8},  // 27 PORT_MUSICLIBRARY_CT
    {0x82562638},  // 28 PORT_AUD_PATCH_NET5
    {0x825629FC},  // 29 PORT_AUD_INVALID_DATA_CHECK
    {0x82563EDC},  // 30 PORT_AUD_HANDLE_MESSAGES
    {0x82575F9C},  // 31 PORT_SONGMGR_ISDEMO_CHECK
    {0x82579098},  // 32 PORT_SONGBLACKLIST
    {0x82579880},  // 33 PORT_SONGLIMIT
    {0x8257D1C0},  // 34 PORT_SETVENUE
    {0x82581634},  // 35 PORT_VIDEO_VENUE_CHECK
    {0x82589C48},  // 36 PORT_MODIFIERMGR_CT
    {0x825A3F58},  // 37 PORT_SONGMETADATALOAD
    {0x825B50F8},  // 38 PORT_KEYSONGUITAR
    {0x825D8078},  // 39 PORT_GETPREFABPORTRAITPATH
    {0x82614A60},  // 40 PORT_FACE_PAINT_CHECK
    {0x82614A9C},  // 41 PORT_TATTOO_CHECK
    {0x82652ACC},  // 42 PORT_SESSION_MASK_CHECK
    {0x82655148},  // 43 PORT_CHARACTER_CLOTHES_CHECK
    {0x8265B910},  // 44 PORT_GETGAMEORIGINBYSYMBOL
    {0x8265BB78},  // 45 PORT_GETSYMBOLBYGAMEORIGIN
    {0x82668C70},  // 46 PORT_OVERSHELLPARTSELECTPROVIDERRELOAD
    {0x82678C88},  // 47 PORT_SETSONGSPEED
    {0x8267A030},  // 48 PORT_GAME_ONGAMEENDED
    {0x8267B1F0},  // 49 PORT_GAME_DT
    {0x8267BF30},  // 50 PORT_GAME_CT
    {0x82680430},  // 51 PORT_UPDATEPRESENCE
    {0x826A118C},  // 52 PORT_GOLD_STAR_CHECK3
    {0x826A15B0},  // 53 PORT_GOLD_STAR_CHECK1
    {0x826A1654},  // 54 PORT_GOLD_STAR_CHECK2
    {0x826E3540},  // 55 PORT_HITTRACKER_RGFRET
    {0x8270FAB8},  // 56 PORT_METAMUSICISLOADED
    {0x82710AB0},  // 57 PORT_METAMUSICLOAD
    {0x82711438},  // 58 PORT_METAMUSICPOLL
    {0x82711A00},  // 59 PORT_METAMUSICSTART
    {0x827182B8},  // 60 PORT_VOICEBEAT_RESET
    {0x8273BEDC},  // 61 PORT_RENDER_RES_Y_PATCH1
    {0x8273BF20},  // 62 PORT_RENDER_RES_X_PATCH1
    {0x8273BF24},  // 63 PORT_RENDER_RES_X_PATCH2
    {0x8274B088},  // 64 PORT_DATANODEGETOBJ
    {0x827562E4},  // 65 PORT_LOADOBJS_BCTRL
    {0x82757B00},  // 66 PORT_DIRLOADER_LOADOBJECTS
    {0x8275D670},  // 67 PORT_DATASET
    {0x8275FF50},  // 68 PORT_DATAONELEM
    {0x82760B38},  // 69 PORT_DATASETELEM
    {0x82765980},  // 70 PORT_DATAINITFUNCS_TAIL
    {0x8276C700},  // 71 PORT_DATAREADFILE
    {0x82783C20},  // 72 PORT_SONGPARSERPITCHTOSLOT
    {0x8278CBB0},  // 73 PORT_WILLBENOSTRUM
    {0x8278E530},  // 74 PORT_ADDGAMEGEM
    {0x827A87F0},  // 75 PORT_GETSONGID
    {0x827AA450},  // 76 PORT_INITSONGMETADATA
    {0x827AA6E8},  // 77 PORT_SONGMETADATACONSTRUCTOR
    {0x827AA7D4},  // 78 PORT_SONG_ID_EVALUATE
    {0x827C04F8},  // 79 PORT_SYMBOLPREINIT
    {0x827C96D8},  // 80 PORT_LOCALIZE
    {0x827D7B38},  // 81 PORT_CACHEMGRXBOX_MOUNTASYNC
    {0x827DD118},  // 82 PORT_SETTRACKSPEED
    {0x8283D710},  // 83 PORT_XAMSHOWFRIENDSUI
    {0x828410C0},  // 84 PORT_QUAZAL_BREAKPOINT
    {0x8284D7E8},  // 85 PORT_XNETSTARTUP
    {0x8284D820},  // 86 PORT_XNETREGISTERKEY
    {0x8284D830},  // 87 PORT_XNETUNREGISTERKEY
    {0x8284D840},  // 88 PORT_XNETXNADDRTOINADDR
    {0x8284D870},  // 89 PORT_XNETUNREGISTERINADDR
    {0x8284D890},  // 90 PORT_XNETCONNECT
    {0x8284D8F8},  // 91 PORT_XNETQOSLOOKUP
    {0x8284D968},  // 92 PORT_XNETGETTITLEXNADDR
    {0x8284DA48},  // 93 PORT_SOCKET_STUB
    {0x82A69C90},  // 94 PORT_XL_XSESSIONCREATE
    {0x82A69E40},  // 95 PORT_XL_XSESSIONMODIFY
    {0x82A69FB0},  // 96 PORT_XL_XSESSIONJOINREMOTE
    {0x82A6A490},  // 97 PORT_XL_XSESSIONSEARCHEX
    {0x82A6A7C8},  // 98 PORT_XL_XINVITEGETACCEPTEDINFO
    {0x82A88268},  // 99 PORT_XL_BYPASS_SG
    {0x82A8ECA8},  // 100 PORT_XL_USESECURESOCKETS
    {0x82AEB888},  // 101 PORT_SETADDRESS
    {0x82AF92B8},  // 102 PORT_STEPSEQUENCEJOBSETSTEP
    {0x82B397B0},  // 103 PORT_QUEUINGSOCKET_BIND
    {0x82B39BA0},  // 104 PORT_VDP_DISABLE1
    {0x82B39E60},  // 105 PORT_VDP_DISABLE2
    {0x82B3A5E4},  // 106 PORT_VDP_DISABLE3
    {0x82B3A5F0},  // 107 PORT_VDP_DISABLE4
    {0x82B8C928},  // 108 PORT_AUD_PATCH_CRASH
    {0x82B8E978},  // 109 PORT_AUD_PATCH_REPL
    {0x82B8F7FC},  // 110 PORT_AUD_PATCH_NET1
    {0x82B8F80C},  // 111 PORT_AUD_PATCH_NET2
    {0x82B8F814},  // 112 PORT_AUD_PATCH_NET3
    {0x82B8F81C},  // 113 PORT_AUD_PATCH_NET4
    {0x82B9B880},  // 114 PORT_GETWIDGETBYNAME
    {0x82BAA308},  // 115 PORT_GETSLOTCOLOR
};

}  // namespace

std::span<rb3e::Site> rb3e::GetSites() { return g_sites; }

// PORT_RUNLOOP_SPARE
REX_MIDASM_BRANCH(rb3e_at_822700E0, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[0]);
}
REX_MIDASM_AT(rb3e_at_822700E0, 0x822700E0, before, 0x822700E4, ctx);

// PORT_FASTSTART_CHECK
REX_MIDASM_BRANCH(rb3e_at_82270F40, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[1]);
}
REX_MIDASM_AT(rb3e_at_82270F40, 0x82270F40, before, 0x82270F44, ctx);

// PORT_STAGEKIT_EXISTS
REX_MIDASM_BRANCH(rb3e_at_8228D03C, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[2]);
}
REX_MIDASM_AT(rb3e_at_8228D03C, 0x8228D03C, before, 0x8228D040, ctx);

// PORT_BANDDIRECTOR_ENTER
REX_EXTERN(__imp__sub_8229A760);
REX_HOOK_RAW(sub_8229A760) {
  if (!rb3e::Enter(ctx, base, g_sites[3])) __imp__sub_8229A760(ctx, base);
}

// PORT_OUTFIGCONFIG_COMPRESSTEXTURES
REX_EXTERN(__imp__sub_8229D0A0);
REX_HOOK_RAW(sub_8229D0A0) {
  if (!rb3e::Enter(ctx, base, g_sites[4])) __imp__sub_8229D0A0(ctx, base);
}

// PORT_BANDCHARDESC_MAKEOUTFITPATH
REX_EXTERN(__imp__sub_82335220);
REX_HOOK_RAW(sub_82335220) {
  if (!rb3e::Enter(ctx, base, g_sites[5])) __imp__sub_82335220(ctx, base);
}

// PORT_XNQOS_PROBE1
REX_MIDASM_BRANCH(rb3e_at_823EE7F8, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[6]);
}
REX_MIDASM_AT(rb3e_at_823EE7F8, 0x823EE7F8, before, 0x823EE7FC, ctx);

// PORT_XNQOS_PROBE2
REX_MIDASM_BRANCH(rb3e_at_823EE800, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[7]);
}
REX_MIDASM_AT(rb3e_at_823EE800, 0x823EE800, before, 0x823EE804, ctx);

// PORT_XNQOS_PROBE3
REX_MIDASM_BRANCH(rb3e_at_823EE80C, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[8]);
}
REX_MIDASM_AT(rb3e_at_823EE80C, 0x823EE80C, before, 0x823EE810, ctx);

// PORT_AUD_PATCH_UNK
REX_MIDASM_BRANCH(rb3e_at_823F6074, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[9]);
}
REX_MIDASM_AT(rb3e_at_823F6074, 0x823F6074, before, 0x823F6078, ctx);

// PORT_RND_ENDWORLD_CALL
REX_MIDASM_BRANCH(rb3e_at_8240F04C, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[10]);
}
REX_MIDASM_AT(rb3e_at_8240F04C, 0x8240F04C, before, 0x8240F050, ctx);

// PORT_RND_PREINIT
REX_EXTERN(__imp__sub_82416138);
REX_HOOK_RAW(sub_82416138) {
  if (!rb3e::Enter(ctx, base, g_sites[11])) __imp__sub_82416138(ctx, base);
}

// PORT_VERTEX_READ_1
REX_MIDASM_BRANCH(rb3e_at_82418704, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[12]);
}
REX_MIDASM_AT(rb3e_at_82418704, 0x82418704, before, 0x82418708, ctx);

// PORT_VERTEX_READ_2
REX_MIDASM_BRANCH(rb3e_at_82418748, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[13]);
}
REX_MIDASM_AT(rb3e_at_82418748, 0x82418748, before, 0x8241874C, ctx);

// PORT_RNDPROPANIMSETFRAME
REX_EXTERN(__imp__sub_82426DD0);
REX_HOOK_RAW(sub_82426DD0) {
  if (!rb3e::Enter(ctx, base, g_sites[14])) __imp__sub_82426DD0(ctx, base);
}

// PORT_RCG_POLL_LOGGEDIN
REX_MIDASM_BRANCH(rb3e_at_824F7178, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[15]);
}
REX_MIDASM_AT(rb3e_at_824F7178, 0x824F7178, before, 0x824F717C, ctx);

// PORT_SETSYSTEMLANGUAGE
REX_EXTERN(__imp__sub_82510590);
REX_HOOK_RAW(sub_82510590) {
  if (!rb3e::Enter(ctx, base, g_sites[16])) __imp__sub_82510590(ctx, base);
}

// PORT_OPTIONSTR_DEFINE
REX_MIDASM_BRANCH(rb3e_at_82510CC8, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[17]);
}
REX_MIDASM_AT(rb3e_at_82510CC8, 0x82510CC8, before, 0x82510CCC, ctx);

// PORT_SYSTEMINIT_BLANK
REX_MIDASM_BRANCH(rb3e_at_825113A4, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[18]);
}
REX_MIDASM_AT(rb3e_at_825113A4, 0x825113A4, before, 0x825113A8, ctx);

// PORT_SETDISKERROR
REX_EXTERN(__imp__sub_82516320);
REX_HOOK_RAW(sub_82516320) {
  if (!rb3e::Enter(ctx, base, g_sites[19])) __imp__sub_82516320(ctx, base);
}

// PORT_NEWFILE
REX_EXTERN(__imp__sub_825173E0);
REX_HOOK_RAW(sub_825173E0) {
  if (!rb3e::Enter(ctx, base, g_sites[20])) __imp__sub_825173E0(ctx, base);
}

// PORT_XBOXCONTENT_CONSTRUCTOR
REX_EXTERN(__imp__sub_8251FB40);
REX_HOOK_RAW(sub_8251FB40) {
  if (!rb3e::Enter(ctx, base, g_sites[21])) __imp__sub_8251FB40(ctx, base);
}

// PORT_STAGEKIT_SET_STATE
REX_EXTERN(__imp__sub_82524DE0);
REX_HOOK_RAW(sub_82524DE0) {
  if (!rb3e::Enter(ctx, base, g_sites[22])) __imp__sub_82524DE0(ctx, base);
}

// PORT_JOYPADGETCACHEDXINPUTCAPS
REX_EXTERN(__imp__sub_82531F08);
REX_HOOK_RAW(sub_82531F08) {
  if (!rb3e::Enter(ctx, base, g_sites[23])) __imp__sub_82531F08(ctx, base);
}

// PORT_MUSICLIBRARYMAT
REX_EXTERN(__imp__sub_8253B440);
REX_HOOK_RAW(sub_8253B440) {
  if (!rb3e::Enter(ctx, base, g_sites[24])) __imp__sub_8253B440(ctx, base);
}

// PORT_MUSICLIBRARYONUNLOAD
REX_EXTERN(__imp__sub_82540450);
REX_HOOK_RAW(sub_82540450) {
  if (!rb3e::Enter(ctx, base, g_sites[25])) __imp__sub_82540450(ctx, base);
}

// PORT_MUSICLIBRARYONENTER
REX_EXTERN(__imp__sub_82542238);
REX_HOOK_RAW(sub_82542238) {
  if (!rb3e::Enter(ctx, base, g_sites[26])) __imp__sub_82542238(ctx, base);
}

// PORT_MUSICLIBRARY_CT
REX_EXTERN(__imp__sub_825451C8);
REX_HOOK_RAW(sub_825451C8) {
  if (!rb3e::Enter(ctx, base, g_sites[27])) __imp__sub_825451C8(ctx, base);
}

// PORT_AUD_PATCH_NET5
REX_MIDASM_BRANCH(rb3e_at_82562638, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[28]);
}
REX_MIDASM_AT(rb3e_at_82562638, 0x82562638, before, 0x8256263C, ctx);

// PORT_AUD_INVALID_DATA_CHECK
REX_MIDASM_BRANCH(rb3e_at_825629FC, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[29]);
}
REX_MIDASM_AT(rb3e_at_825629FC, 0x825629FC, before, 0x82562A00, ctx);

// PORT_AUD_HANDLE_MESSAGES
REX_MIDASM_BRANCH(rb3e_at_82563EDC, (PPCContext& ctx)) {
  return rb3e::Changed(ctx, g_sites[30]);
}
REX_MIDASM_AT(rb3e_at_82563EDC, 0x82563EDC, before, 0x82564048, ctx);

// PORT_SONGMGR_ISDEMO_CHECK
REX_MIDASM_BRANCH(rb3e_at_82575F9C, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[31]);
}
REX_MIDASM_AT(rb3e_at_82575F9C, 0x82575F9C, before, 0x82575FA0, ctx);

// PORT_SONGBLACKLIST
REX_MIDASM_BRANCH(rb3e_at_82579098, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[32]);
}
REX_MIDASM_AT(rb3e_at_82579098, 0x82579098, before, 0x8257909C, ctx);

// PORT_SONGLIMIT
REX_MIDASM_BRANCH(rb3e_at_82579880, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[33]);
}
REX_MIDASM_AT(rb3e_at_82579880, 0x82579880, before, 0x82579884, ctx);

// PORT_SETVENUE
REX_EXTERN(__imp__sub_8257D1C0);
REX_HOOK_RAW(sub_8257D1C0) {
  if (!rb3e::Enter(ctx, base, g_sites[34])) __imp__sub_8257D1C0(ctx, base);
}

// PORT_VIDEO_VENUE_CHECK
REX_MIDASM_BRANCH(rb3e_at_82581634, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[35]);
}
REX_MIDASM_AT(rb3e_at_82581634, 0x82581634, before, 0x82581638, ctx);

// PORT_MODIFIERMGR_CT
REX_EXTERN(__imp__sub_82589C48);
REX_HOOK_RAW(sub_82589C48) {
  if (!rb3e::Enter(ctx, base, g_sites[36])) __imp__sub_82589C48(ctx, base);
}

// PORT_SONGMETADATALOAD
REX_EXTERN(__imp__sub_825A3F58);
REX_HOOK_RAW(sub_825A3F58) {
  if (!rb3e::Enter(ctx, base, g_sites[37])) __imp__sub_825A3F58(ctx, base);
}

// PORT_KEYSONGUITAR
REX_EXTERN(__imp__sub_825B50F8);
REX_HOOK_RAW(sub_825B50F8) {
  if (!rb3e::Enter(ctx, base, g_sites[38])) __imp__sub_825B50F8(ctx, base);
}

// PORT_GETPREFABPORTRAITPATH
REX_EXTERN(__imp__sub_825D8078);
REX_HOOK_RAW(sub_825D8078) {
  if (!rb3e::Enter(ctx, base, g_sites[39])) __imp__sub_825D8078(ctx, base);
}

// PORT_FACE_PAINT_CHECK
REX_MIDASM_BRANCH(rb3e_at_82614A60, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[40]);
}
REX_MIDASM_AT(rb3e_at_82614A60, 0x82614A60, before, 0x82614A64, ctx);

// PORT_TATTOO_CHECK
REX_MIDASM_BRANCH(rb3e_at_82614A9C, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[41]);
}
REX_MIDASM_AT(rb3e_at_82614A9C, 0x82614A9C, before, 0x82614AA0, ctx);

// PORT_SESSION_MASK_CHECK
REX_MIDASM_BRANCH(rb3e_at_82652ACC, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[42]);
}
REX_MIDASM_AT(rb3e_at_82652ACC, 0x82652ACC, before, 0x82652AD0, ctx);

// PORT_CHARACTER_CLOTHES_CHECK
REX_EXTERN(__imp__sub_82655148);
REX_HOOK_RAW(sub_82655148) {
  if (!rb3e::Enter(ctx, base, g_sites[43])) __imp__sub_82655148(ctx, base);
}

// PORT_GETGAMEORIGINBYSYMBOL
REX_EXTERN(__imp__sub_8265B910);
REX_HOOK_RAW(sub_8265B910) {
  if (!rb3e::Enter(ctx, base, g_sites[44])) __imp__sub_8265B910(ctx, base);
}

// PORT_GETSYMBOLBYGAMEORIGIN
REX_EXTERN(__imp__sub_8265BB78);
REX_HOOK_RAW(sub_8265BB78) {
  if (!rb3e::Enter(ctx, base, g_sites[45])) __imp__sub_8265BB78(ctx, base);
}

// PORT_OVERSHELLPARTSELECTPROVIDERRELOAD
REX_EXTERN(__imp__sub_82668C70);
REX_HOOK_RAW(sub_82668C70) {
  if (!rb3e::Enter(ctx, base, g_sites[46])) __imp__sub_82668C70(ctx, base);
}

// PORT_SETSONGSPEED
REX_EXTERN(__imp__sub_82678C88);
REX_HOOK_RAW(sub_82678C88) {
  if (!rb3e::Enter(ctx, base, g_sites[47])) __imp__sub_82678C88(ctx, base);
}

// PORT_GAME_ONGAMEENDED
REX_EXTERN(__imp__sub_8267A030);
REX_HOOK_RAW(sub_8267A030) {
  if (!rb3e::Enter(ctx, base, g_sites[48])) __imp__sub_8267A030(ctx, base);
}

// PORT_GAME_DT
REX_EXTERN(__imp__sub_8267B1F0);
REX_HOOK_RAW(sub_8267B1F0) {
  if (!rb3e::Enter(ctx, base, g_sites[49])) __imp__sub_8267B1F0(ctx, base);
}

// PORT_GAME_CT
REX_EXTERN(__imp__sub_8267BF30);
REX_HOOK_RAW(sub_8267BF30) {
  if (!rb3e::Enter(ctx, base, g_sites[50])) __imp__sub_8267BF30(ctx, base);
}

// PORT_UPDATEPRESENCE
REX_EXTERN(__imp__sub_82680430);
REX_HOOK_RAW(sub_82680430) {
  if (!rb3e::Enter(ctx, base, g_sites[51])) __imp__sub_82680430(ctx, base);
}

// PORT_GOLD_STAR_CHECK3
REX_MIDASM_BRANCH(rb3e_at_826A118C, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[52]);
}
REX_MIDASM_AT(rb3e_at_826A118C, 0x826A118C, before, 0x826A1190, ctx);

// PORT_GOLD_STAR_CHECK1
REX_MIDASM_BRANCH(rb3e_at_826A15B0, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[53]);
}
REX_MIDASM_AT(rb3e_at_826A15B0, 0x826A15B0, before, 0x826A15B4, ctx);

// PORT_GOLD_STAR_CHECK2
REX_MIDASM_BRANCH(rb3e_at_826A1654, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[54]);
}
REX_MIDASM_AT(rb3e_at_826A1654, 0x826A1654, before, 0x826A1658, ctx);

// PORT_HITTRACKER_RGFRET
REX_EXTERN(__imp__sub_826E3540);
REX_HOOK_RAW(sub_826E3540) {
  if (!rb3e::Enter(ctx, base, g_sites[55])) __imp__sub_826E3540(ctx, base);
}

// PORT_METAMUSICISLOADED
REX_EXTERN(__imp__sub_8270FAB8);
REX_HOOK_RAW(sub_8270FAB8) {
  if (!rb3e::Enter(ctx, base, g_sites[56])) __imp__sub_8270FAB8(ctx, base);
}

// PORT_METAMUSICLOAD
REX_EXTERN(__imp__sub_82710AB0);
REX_HOOK_RAW(sub_82710AB0) {
  if (!rb3e::Enter(ctx, base, g_sites[57])) __imp__sub_82710AB0(ctx, base);
}

// PORT_METAMUSICPOLL
REX_EXTERN(__imp__sub_82711438);
REX_HOOK_RAW(sub_82711438) {
  if (!rb3e::Enter(ctx, base, g_sites[58])) __imp__sub_82711438(ctx, base);
}

// PORT_METAMUSICSTART
REX_EXTERN(__imp__sub_82711A00);
REX_HOOK_RAW(sub_82711A00) {
  if (!rb3e::Enter(ctx, base, g_sites[59])) __imp__sub_82711A00(ctx, base);
}

// PORT_VOICEBEAT_RESET
REX_EXTERN(__imp__sub_827182B8);
REX_HOOK_RAW(sub_827182B8) {
  if (!rb3e::Enter(ctx, base, g_sites[60])) __imp__sub_827182B8(ctx, base);
}

// PORT_RENDER_RES_Y_PATCH1
REX_MIDASM_BRANCH(rb3e_at_8273BEDC, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[61]);
}
REX_MIDASM_AT(rb3e_at_8273BEDC, 0x8273BEDC, before, 0x8273BEE0, ctx);

// PORT_RENDER_RES_X_PATCH1
REX_MIDASM_BRANCH(rb3e_at_8273BF20, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[62]);
}
REX_MIDASM_AT(rb3e_at_8273BF20, 0x8273BF20, before, 0x8273BF24, ctx);

// PORT_RENDER_RES_X_PATCH2
REX_MIDASM_BRANCH(rb3e_at_8273BF24, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[63]);
}
REX_MIDASM_AT(rb3e_at_8273BF24, 0x8273BF24, before, 0x8273BF28, ctx);

// PORT_DATANODEGETOBJ
REX_EXTERN(__imp__sub_8274B088);
REX_HOOK_RAW(sub_8274B088) {
  if (!rb3e::Enter(ctx, base, g_sites[64])) __imp__sub_8274B088(ctx, base);
}

// PORT_LOADOBJS_BCTRL
REX_MIDASM_BRANCH(rb3e_at_827562E4, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[65]);
}
REX_MIDASM_AT(rb3e_at_827562E4, 0x827562E4, before, 0x827562E8, ctx);

// PORT_DIRLOADER_LOADOBJECTS
REX_EXTERN(__imp__sub_82757B00);
REX_HOOK_RAW(sub_82757B00) {
  if (!rb3e::Enter(ctx, base, g_sites[66])) __imp__sub_82757B00(ctx, base);
}

// PORT_DATASET
REX_EXTERN(rb3dx_DataSetOriginal);
REX_HOOK_RAW(sub_8275D670) {
  if (!rb3e::Enter(ctx, base, g_sites[67])) rb3dx_DataSetOriginal(ctx, base);
}

// PORT_DATAONELEM
REX_EXTERN(__imp__sub_8275FF50);
REX_HOOK_RAW(sub_8275FF50) {
  if (!rb3e::Enter(ctx, base, g_sites[68])) __imp__sub_8275FF50(ctx, base);
}

// PORT_DATASETELEM
REX_EXTERN(__imp__sub_82760B38);
REX_HOOK_RAW(sub_82760B38) {
  if (!rb3e::Enter(ctx, base, g_sites[69])) __imp__sub_82760B38(ctx, base);
}

// PORT_DATAINITFUNCS_TAIL
REX_MIDASM_HOOK(rb3e_at_82765980, (PPCContext& ctx)) {
  rb3e::CallBeforeReturn(ctx, g_sites[70]);
}
REX_MIDASM_AT(rb3e_at_82765980, 0x82765980, before, ctx);

// PORT_DATAREADFILE
REX_EXTERN(__imp__sub_8276C700);
REX_HOOK_RAW(sub_8276C700) {
  if (!rb3e::Enter(ctx, base, g_sites[71])) __imp__sub_8276C700(ctx, base);
}

// PORT_SONGPARSERPITCHTOSLOT
REX_EXTERN(__imp__sub_82783C20);
REX_HOOK_RAW(sub_82783C20) {
  if (!rb3e::Enter(ctx, base, g_sites[72])) __imp__sub_82783C20(ctx, base);
}

// PORT_WILLBENOSTRUM
REX_EXTERN(__imp__sub_8278CBB0);
REX_HOOK_RAW(sub_8278CBB0) {
  if (!rb3e::Enter(ctx, base, g_sites[73])) __imp__sub_8278CBB0(ctx, base);
}

// PORT_ADDGAMEGEM
REX_EXTERN(__imp__sub_8278E530);
REX_HOOK_RAW(sub_8278E530) {
  if (!rb3e::Enter(ctx, base, g_sites[74])) __imp__sub_8278E530(ctx, base);
}

// PORT_GETSONGID
REX_EXTERN(__imp__sub_827A87F0);
REX_HOOK_RAW(sub_827A87F0) {
  if (!rb3e::Enter(ctx, base, g_sites[75])) __imp__sub_827A87F0(ctx, base);
}

// PORT_INITSONGMETADATA
REX_EXTERN(__imp__sub_827AA450);
REX_HOOK_RAW(sub_827AA450) {
  if (!rb3e::Enter(ctx, base, g_sites[76])) __imp__sub_827AA450(ctx, base);
}

// PORT_SONGMETADATACONSTRUCTOR
REX_EXTERN(__imp__sub_827AA6E8);
REX_HOOK_RAW(sub_827AA6E8) {
  if (!rb3e::Enter(ctx, base, g_sites[77])) __imp__sub_827AA6E8(ctx, base);
}

// PORT_SONG_ID_EVALUATE
REX_MIDASM_BRANCH(rb3e_at_827AA7D4, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[78]);
}
REX_MIDASM_AT(rb3e_at_827AA7D4, 0x827AA7D4, before, 0x827AA7D8, ctx);

// PORT_SYMBOLPREINIT
REX_EXTERN(__imp__sub_827C04F8);
REX_HOOK_RAW(sub_827C04F8) {
  if (!rb3e::Enter(ctx, base, g_sites[79])) __imp__sub_827C04F8(ctx, base);
}

// PORT_LOCALIZE
REX_EXTERN(__imp__sub_827C96D8);
REX_HOOK_RAW(sub_827C96D8) {
  if (!rb3e::Enter(ctx, base, g_sites[80])) __imp__sub_827C96D8(ctx, base);
}

// PORT_CACHEMGRXBOX_MOUNTASYNC
REX_EXTERN(__imp__sub_827D7B38);
REX_HOOK_RAW(sub_827D7B38) {
  if (!rb3e::Enter(ctx, base, g_sites[81])) __imp__sub_827D7B38(ctx, base);
}

// PORT_SETTRACKSPEED
REX_EXTERN(__imp__sub_827DD118);
REX_HOOK_RAW(sub_827DD118) {
  if (!rb3e::Enter(ctx, base, g_sites[82])) __imp__sub_827DD118(ctx, base);
}

// PORT_XAMSHOWFRIENDSUI
REX_EXTERN(__imp__sub_8283D710);
REX_HOOK_RAW(sub_8283D710) {
  if (!rb3e::Enter(ctx, base, g_sites[83])) __imp__sub_8283D710(ctx, base);
}

// PORT_QUAZAL_BREAKPOINT
REX_EXTERN(__imp__sub_828410C0);
REX_HOOK_RAW(sub_828410C0) {
  if (!rb3e::Enter(ctx, base, g_sites[84])) __imp__sub_828410C0(ctx, base);
}

// PORT_XNETSTARTUP
REX_EXTERN(__imp__sub_8284D7E8);
REX_HOOK_RAW(sub_8284D7E8) {
  if (!rb3e::Enter(ctx, base, g_sites[85])) __imp__sub_8284D7E8(ctx, base);
}

// PORT_XNETREGISTERKEY
REX_EXTERN(__imp__sub_8284D820);
REX_HOOK_RAW(sub_8284D820) {
  if (!rb3e::Enter(ctx, base, g_sites[86])) __imp__sub_8284D820(ctx, base);
}

// PORT_XNETUNREGISTERKEY
REX_EXTERN(__imp__sub_8284D830);
REX_HOOK_RAW(sub_8284D830) {
  if (!rb3e::Enter(ctx, base, g_sites[87])) __imp__sub_8284D830(ctx, base);
}

// PORT_XNETXNADDRTOINADDR
REX_EXTERN(__imp__sub_8284D840);
REX_HOOK_RAW(sub_8284D840) {
  if (!rb3e::Enter(ctx, base, g_sites[88])) __imp__sub_8284D840(ctx, base);
}

// PORT_XNETUNREGISTERINADDR
REX_EXTERN(__imp__sub_8284D870);
REX_HOOK_RAW(sub_8284D870) {
  if (!rb3e::Enter(ctx, base, g_sites[89])) __imp__sub_8284D870(ctx, base);
}

// PORT_XNETCONNECT
REX_EXTERN(__imp__sub_8284D890);
REX_HOOK_RAW(sub_8284D890) {
  if (!rb3e::Enter(ctx, base, g_sites[90])) __imp__sub_8284D890(ctx, base);
}

// PORT_XNETQOSLOOKUP
REX_EXTERN(__imp__sub_8284D8F8);
REX_HOOK_RAW(sub_8284D8F8) {
  if (!rb3e::Enter(ctx, base, g_sites[91])) __imp__sub_8284D8F8(ctx, base);
}

// PORT_XNETGETTITLEXNADDR
REX_EXTERN(__imp__sub_8284D968);
REX_HOOK_RAW(sub_8284D968) {
  if (!rb3e::Enter(ctx, base, g_sites[92])) __imp__sub_8284D968(ctx, base);
}

// PORT_SOCKET_STUB
REX_EXTERN(__imp__sub_8284DA48);
REX_HOOK_RAW(sub_8284DA48) {
  if (!rb3e::Enter(ctx, base, g_sites[93])) __imp__sub_8284DA48(ctx, base);
}

// PORT_XL_XSESSIONCREATE
REX_EXTERN(__imp__sub_82A69C90);
REX_HOOK_RAW(sub_82A69C90) {
  if (!rb3e::Enter(ctx, base, g_sites[94])) __imp__sub_82A69C90(ctx, base);
}

// PORT_XL_XSESSIONMODIFY
REX_EXTERN(__imp__sub_82A69E40);
REX_HOOK_RAW(sub_82A69E40) {
  if (!rb3e::Enter(ctx, base, g_sites[95])) __imp__sub_82A69E40(ctx, base);
}

// PORT_XL_XSESSIONJOINREMOTE
REX_EXTERN(__imp__sub_82A69FB0);
REX_HOOK_RAW(sub_82A69FB0) {
  if (!rb3e::Enter(ctx, base, g_sites[96])) __imp__sub_82A69FB0(ctx, base);
}

// PORT_XL_XSESSIONSEARCHEX
REX_EXTERN(__imp__sub_82A6A490);
REX_HOOK_RAW(sub_82A6A490) {
  if (!rb3e::Enter(ctx, base, g_sites[97])) __imp__sub_82A6A490(ctx, base);
}

// PORT_XL_XINVITEGETACCEPTEDINFO
REX_EXTERN(__imp__sub_82A6A7C8);
REX_HOOK_RAW(sub_82A6A7C8) {
  if (!rb3e::Enter(ctx, base, g_sites[98])) __imp__sub_82A6A7C8(ctx, base);
}

// PORT_XL_BYPASS_SG
REX_MIDASM_BRANCH(rb3e_at_82A88268, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[99]);
}
REX_MIDASM_AT(rb3e_at_82A88268, 0x82A88268, before, 0x82A8826C, ctx);

// PORT_XL_USESECURESOCKETS
REX_EXTERN(__imp__sub_82A8ECA8);
REX_HOOK_RAW(sub_82A8ECA8) {
  if (!rb3e::Enter(ctx, base, g_sites[100])) __imp__sub_82A8ECA8(ctx, base);
}

// PORT_SETADDRESS
REX_EXTERN(__imp__sub_82AEB888);
REX_HOOK_RAW(sub_82AEB888) {
  if (!rb3e::Enter(ctx, base, g_sites[101])) __imp__sub_82AEB888(ctx, base);
}

// PORT_STEPSEQUENCEJOBSETSTEP
REX_EXTERN(__imp__sub_82AF92B8);
REX_HOOK_RAW(sub_82AF92B8) {
  if (!rb3e::Enter(ctx, base, g_sites[102])) __imp__sub_82AF92B8(ctx, base);
}

// PORT_QUEUINGSOCKET_BIND
REX_EXTERN(__imp__sub_82B397B0);
REX_HOOK_RAW(sub_82B397B0) {
  if (!rb3e::Enter(ctx, base, g_sites[103])) __imp__sub_82B397B0(ctx, base);
}

// PORT_VDP_DISABLE1
REX_MIDASM_BRANCH(rb3e_at_82B39BA0, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[104]);
}
REX_MIDASM_AT(rb3e_at_82B39BA0, 0x82B39BA0, before, 0x82B39BA4, ctx);

// PORT_VDP_DISABLE2
REX_MIDASM_BRANCH(rb3e_at_82B39E60, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[105]);
}
REX_MIDASM_AT(rb3e_at_82B39E60, 0x82B39E60, before, 0x82B39E64, ctx);

// PORT_VDP_DISABLE3
REX_MIDASM_BRANCH(rb3e_at_82B3A5E4, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[106]);
}
REX_MIDASM_AT(rb3e_at_82B3A5E4, 0x82B3A5E4, before, 0x82B3A5E8, ctx);

// PORT_VDP_DISABLE4
REX_MIDASM_BRANCH(rb3e_at_82B3A5F0, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[107]);
}
REX_MIDASM_AT(rb3e_at_82B3A5F0, 0x82B3A5F0, before, 0x82B3A5F4, ctx);

// PORT_AUD_PATCH_CRASH
REX_EXTERN(__imp__sub_82B8C928);
REX_HOOK_RAW(sub_82B8C928) {
  if (!rb3e::Enter(ctx, base, g_sites[108])) __imp__sub_82B8C928(ctx, base);
}

// PORT_AUD_PATCH_REPL
REX_MIDASM_BRANCH(rb3e_at_82B8E978, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[109]);
}
REX_MIDASM_AT(rb3e_at_82B8E978, 0x82B8E978, before, 0x82B8E97C, ctx);

// PORT_AUD_PATCH_NET1
REX_MIDASM_BRANCH(rb3e_at_82B8F7FC, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[110]);
}
REX_MIDASM_AT(rb3e_at_82B8F7FC, 0x82B8F7FC, before, 0x82B8F800, ctx);

// PORT_AUD_PATCH_NET2
REX_MIDASM_BRANCH(rb3e_at_82B8F80C, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[111]);
}
REX_MIDASM_AT(rb3e_at_82B8F80C, 0x82B8F80C, before, 0x82B8F810, ctx);

// PORT_AUD_PATCH_NET3
REX_MIDASM_BRANCH(rb3e_at_82B8F814, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[112]);
}
REX_MIDASM_AT(rb3e_at_82B8F814, 0x82B8F814, before, 0x82B8F818, ctx);

// PORT_AUD_PATCH_NET4
REX_MIDASM_BRANCH(rb3e_at_82B8F81C, (PPCContext& ctx)) {
  return rb3e::Step(ctx, g_sites[113]);
}
REX_MIDASM_AT(rb3e_at_82B8F81C, 0x82B8F81C, before, 0x82B8F820, ctx);

// PORT_GETWIDGETBYNAME
REX_EXTERN(__imp__sub_82B9B880);
REX_HOOK_RAW(sub_82B9B880) {
  if (!rb3e::Enter(ctx, base, g_sites[114])) __imp__sub_82B9B880(ctx, base);
}

// PORT_GETSLOTCOLOR
REX_EXTERN(__imp__sub_82BAA308);
REX_HOOK_RAW(sub_82BAA308) {
  if (!rb3e::Enter(ctx, base, g_sites[115])) __imp__sub_82BAA308(ctx, base);
}

::PPCFunc* rb3e::FindOriginal(u32 address) {
  switch (address) {
    case 0x8229A760: return __imp__sub_8229A760;
    case 0x8229D0A0: return __imp__sub_8229D0A0;
    case 0x82335220: return __imp__sub_82335220;
    case 0x82416138: return __imp__sub_82416138;
    case 0x82426DD0: return __imp__sub_82426DD0;
    case 0x82510590: return __imp__sub_82510590;
    case 0x82516320: return __imp__sub_82516320;
    case 0x825173E0: return __imp__sub_825173E0;
    case 0x8251FB40: return __imp__sub_8251FB40;
    case 0x82524DE0: return __imp__sub_82524DE0;
    case 0x82531F08: return __imp__sub_82531F08;
    case 0x8253B440: return __imp__sub_8253B440;
    case 0x82540450: return __imp__sub_82540450;
    case 0x82542238: return __imp__sub_82542238;
    case 0x825451C8: return __imp__sub_825451C8;
    case 0x8257D1C0: return __imp__sub_8257D1C0;
    case 0x82589C48: return __imp__sub_82589C48;
    case 0x825A3F58: return __imp__sub_825A3F58;
    case 0x825B50F8: return __imp__sub_825B50F8;
    case 0x825D8078: return __imp__sub_825D8078;
    case 0x82655148: return __imp__sub_82655148;
    case 0x8265B910: return __imp__sub_8265B910;
    case 0x8265BB78: return __imp__sub_8265BB78;
    case 0x82668C70: return __imp__sub_82668C70;
    case 0x82678C88: return __imp__sub_82678C88;
    case 0x8267A030: return __imp__sub_8267A030;
    case 0x8267B1F0: return __imp__sub_8267B1F0;
    case 0x8267BF30: return __imp__sub_8267BF30;
    case 0x82680430: return __imp__sub_82680430;
    case 0x826E3540: return __imp__sub_826E3540;
    case 0x8270FAB8: return __imp__sub_8270FAB8;
    case 0x82710AB0: return __imp__sub_82710AB0;
    case 0x82711438: return __imp__sub_82711438;
    case 0x82711A00: return __imp__sub_82711A00;
    case 0x827182B8: return __imp__sub_827182B8;
    case 0x8274B088: return __imp__sub_8274B088;
    case 0x82757B00: return __imp__sub_82757B00;
    case 0x8275D670: return rb3dx_DataSetOriginal;
    case 0x8275FF50: return __imp__sub_8275FF50;
    case 0x82760B38: return __imp__sub_82760B38;
    case 0x8276C700: return __imp__sub_8276C700;
    case 0x82783C20: return __imp__sub_82783C20;
    case 0x8278CBB0: return __imp__sub_8278CBB0;
    case 0x8278E530: return __imp__sub_8278E530;
    case 0x827A87F0: return __imp__sub_827A87F0;
    case 0x827AA450: return __imp__sub_827AA450;
    case 0x827AA6E8: return __imp__sub_827AA6E8;
    case 0x827C04F8: return __imp__sub_827C04F8;
    case 0x827C96D8: return __imp__sub_827C96D8;
    case 0x827D7B38: return __imp__sub_827D7B38;
    case 0x827DD118: return __imp__sub_827DD118;
    case 0x8283D710: return __imp__sub_8283D710;
    case 0x828410C0: return __imp__sub_828410C0;
    case 0x8284D7E8: return __imp__sub_8284D7E8;
    case 0x8284D820: return __imp__sub_8284D820;
    case 0x8284D830: return __imp__sub_8284D830;
    case 0x8284D840: return __imp__sub_8284D840;
    case 0x8284D870: return __imp__sub_8284D870;
    case 0x8284D890: return __imp__sub_8284D890;
    case 0x8284D8F8: return __imp__sub_8284D8F8;
    case 0x8284D968: return __imp__sub_8284D968;
    case 0x8284DA48: return __imp__sub_8284DA48;
    case 0x82A69C90: return __imp__sub_82A69C90;
    case 0x82A69E40: return __imp__sub_82A69E40;
    case 0x82A69FB0: return __imp__sub_82A69FB0;
    case 0x82A6A490: return __imp__sub_82A6A490;
    case 0x82A6A7C8: return __imp__sub_82A6A7C8;
    case 0x82A8ECA8: return __imp__sub_82A8ECA8;
    case 0x82AEB888: return __imp__sub_82AEB888;
    case 0x82AF92B8: return __imp__sub_82AF92B8;
    case 0x82B397B0: return __imp__sub_82B397B0;
    case 0x82B8C928: return __imp__sub_82B8C928;
    case 0x82B9B880: return __imp__sub_82B9B880;
    case 0x82BAA308: return __imp__sub_82BAA308;
    default: return nullptr;
  }
}
