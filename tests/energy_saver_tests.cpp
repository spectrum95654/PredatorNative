#include "controls/windows/modes/energy_saver_model.hpp"
using namespace energy_saver_model;
static_assert(preference(1) == 1 && preference(2) == 0 && preference(0) == -1 && preference(3) == -1);
static_assert(next(preference(1)) == 0 && next(preference(2)) == 1 && next(-1) == -1);
static_assert(request(1) == 1 && request(0) == 2 && request(-1) == 0);
static_assert(confirmed(1, preference(1)) && confirmed(0, preference(2)));
static_assert(!confirmed(1, preference(2)) && !confirmed(0, -1) && !confirmed(-1, -1));
static_assert(!supported_build(22631) && supported_build(26100) && supported_build(26300));
static_assert(wnf_name == 0x41C6013DA3BC3075ULL);

int main() {
    return 0;
}
