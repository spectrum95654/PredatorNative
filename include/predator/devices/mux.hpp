#pragma once
#include "predator/protocol/config_protocol.hpp"

namespace predator {
struct MuxState {
    MuxMode configured;
    unsigned capabilities;
};

MuxState read_mux();
void set_mux(MuxMode);
}
