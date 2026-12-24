#include "nexus/providers/acer/profile_reference.hpp"
#include "nexus/providers/acer/osd_protocol.hpp"
#include <stdexcept>
using namespace nexus;

void verify(bool b) {
    if (!b)
        throw std::runtime_error("reference mismatch");
}

int main() {
    constexpr unsigned pl1[] = {130, 105, 80, 55, 45};
    for (unsigned i = 0; i < 5; ++i) {
        auto p = static_cast<Profile>(i);
        auto r = profile_reference(p);
        verify(r && r->profile == p && r->pl1_dynamic_w == pl1[i] && r->pl1_static_w == 130 &&
               r->pl2_static_w == 160 && r->pl2_dynamic_w == (i == 4 ? 50u : 160u));
        verify(profile_osd(p) == static_cast<OsdState>(i));
    }
    verify(!profile_reference(static_cast<Profile>(255)));
    auto b = profile_reference(Profile::Balanced);
    verify(b->gpu_sample_count == 4 && b->gpu_min_w() == 106.49 && b->gpu_max_w() == 107.81);
    verify(profile_reference(Profile::Quiet)->gpu_min_w() == 93.61);
    verify(caps_osd(true) == OsdState::CapsOn && caps_osd(false) == OsdState::CapsOff &&
           num_osd(true) == OsdState::NumOn && num_osd(false) == OsdState::NumOff &&
           microphone_osd(true) == OsdState::MicMuted && microphone_osd(false) == OsdState::MicActive &&
           touchpad_osd(true) == OsdState::TouchpadOn && touchpad_osd(false) == OsdState::TouchpadOff);
    auto p = osd_position(0, 0, 2560, 1600, 178);
    verify(p.x == 1191 && p.y == 32 && osd_reference_duration_ms == 1000);
    auto q = osd_position(-1920, 0, 1920, 1080, 178);
    verify(q.x == -1049 && q.y == 21);
    verify(osd_position(0, 0, 2560, 1600, 178, 34).y == 34);
}
