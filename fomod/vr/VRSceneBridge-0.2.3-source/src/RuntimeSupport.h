#pragma once
#include <cstdint>
namespace bridge {
// SKSEVR marks the packed runtime with subversion 1; PE file versions use 0.
constexpr bool supportsRuntime(std::uint32_t packed) {
    return packed==0x010400F0 || packed==0x010400F1;
}
}
