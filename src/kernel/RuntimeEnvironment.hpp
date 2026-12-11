#pragma once

#include "memoryengine.hpp"
#include "maps_service.hpp"

namespace externaltest {
class RuntimeEnvironment {
public:
    RuntimeEnvironment() : maps_(memory_) {}
    MemoryEngine& Memory() { return memory_; }
    MapsService& Maps() { return maps_; }

private:
    MemoryEngine memory_;
    MapsService maps_;
};
}
