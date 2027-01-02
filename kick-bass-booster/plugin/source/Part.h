#pragma once
#include <string_view>
/** Which instrument this is. The same sources make three plugins: KICK BASS BOOSTER (0), KICK BOOSTER (1) and BASS BOOSTER (2).
    Names, codes and folders of each are its identity in saved projects, on the disk and for updates: never change them. */
#ifndef KBB_PART
 #define KBB_PART 0
#endif
#if KBB_PART == 1
 #define KBB_NAME "KICK BOOSTER"
 #define KBB_SLUG "KICK-BOOSTER"
 #define KBB_TAG "latest-kick-booster"
 #define KBB_BUNDLE "audio.kickbooster.synth"
 #define KBB_FORMAT "kick-booster"
#elif KBB_PART == 2
 #define KBB_NAME "BASS BOOSTER"
 #define KBB_SLUG "BASS-BOOSTER"
 #define KBB_TAG "latest-bass-booster"
 #define KBB_BUNDLE "audio.bassbooster.synth"
 #define KBB_FORMAT "bass-booster"
#else
 #define KBB_NAME "KICK BASS BOOSTER"
 #define KBB_SLUG "KICK-BASS-BOOSTER"
 #define KBB_TAG "latest-kick-bass-booster"
 #define KBB_BUNDLE "audio.kickbassbooster.synth"
 #define KBB_FORMAT "kick-bass-booster"
#endif
namespace part {
constexpr int lane = KBB_PART - 1;                          // -1: both halves, 0: the kick and the drums, 1: the bass; see Engine::only
constexpr bool alone = lane >= 0;
constexpr const char* half = lane == 1 ? "bass" : "kick";
/** The parameters this instrument shows to the host, saves and lets one touch. The same as ownParam in web/app.js. */
constexpr bool owns (std::string_view id) {
    const auto any = [id] (std::initializer_list<std::string_view> starts) { for (auto s : starts) if (id.substr (0, s.size()) == s) return true; return false; };
    return lane == 0 ? ! any ({ "b_", "bs_", "m_b", "w_b", "x_phase", "g_gate" }) : lane == 1 ? ! any ({ "k_", "ks_", "kl_", "m_k", "m_dmute", "d_", "w_k" }) : true;
}
}
