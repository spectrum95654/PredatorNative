#include "nexus/providers/acer/controller.hpp"
#include <vector>
#include "nexus/providers/acer/touchpad.hpp"
#include "nexus/providers/acer/keyboard.hpp"
#include <cstdlib>
#include <iostream>
#include <set>
using namespace nexus;

void check(bool v) {
    if (!v) {
        std::cerr << "FAIL modular\n";
        std::exit(1);
    }
}

int main() {
    std::vector<OsdState> shown;
    unsigned activate = 0, session = 0;
    Controller c({}, {[&](OsdState s) { shown.push_back(s); }, [&] { ++activate; },
                      [&](SessionChange) { ++session; }});
    EventDispatcher d([&](const Event &e) { c.handle(e); });
    for (auto p : {Profile::Turbo, Profile::Performance, Profile::Balanced, Profile::Quiet, Profile::Eco})
        check(d.publish(ProfileChanged{p}));
    for (bool b : {true, false}) {
        d.publish(CapsChanged{b});
        d.publish(NumChanged{b});
        d.publish(MicChanged{b});
        d.publish(TouchpadChanged{b});
    }
    check(shown.size() == 13);
    check(std::set<OsdState>(shown.begin(), shown.end()).size() == 13);
    d.publish(PredatorRequested{});
    d.publish(SessionChanged{SessionChange::Resume});
    check(activate == 1 && session == 1);
    Preferences prefs;
    prefs.osd_enabled = false;
    c.preferences(prefs);
    d.publish(CapsChanged{true});
    d.publish(PredatorRequested{});
    check(shown.size() == 13 && activate == 2);
    unsigned touch = 0;
    TouchpadState t;
    EventSink sink = [&](const Event &) { ++touch; };
    check(t.confirm(true, sink));
    check(!t.confirm(true, sink));
    check(t.confirm(false, sink));
    t.invalidate();
    check(t.confirm(true, sink));
    check(touch == 3);
    LockKeyState locks;
    unsigned key = 0;
    EventSink ks = [&](const Event &) { ++key; };
    locks.confirm({false, false}, ks);
    locks.confirm({true, true}, ks);
    locks.confirm({true, true}, ks);
    check(key == 2);
    locks.invalidate();
    locks.confirm({false, false}, ks);
    check(key == 2);
    check(!EventDispatcher{}.publish(PredatorRequested{}));
    std::cout << "OK: 13 OSD routes, activation/session, state deduplication\n";
}
