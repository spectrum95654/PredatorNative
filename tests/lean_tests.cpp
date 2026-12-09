#include "predator/telemetry.hpp"
#include "predator/profile_reference.hpp"
#include "predator/protocol.hpp"
#include <cstdlib>
int main(){const auto& r=predator::memory_reference_states(); if(&r!=&predator::memory_states || r[0].nominal_mt_s!=4000 || r[1].nominal_mt_s!=6400 || predator::reference_dimm_count!=2 || predator::reference_dimm_gib!=16 || predator::profile_references.size()!=5 || predator::sensor_value(0x2600,true)!=38 || predator::sensor_value(0,true).has_value()) return EXIT_FAILURE;return EXIT_SUCCESS;}
