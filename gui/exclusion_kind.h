#ifndef SETSMITH_EXCLUSION_KIND_H
#define SETSMITH_EXCLUSION_KIND_H

#include <array>
#include <cstddef>
#include <string>
#include <vector>

// what a left out name stands for
enum class exclusion_kind { piece, decoration, material };

inline constexpr std::size_t EXCLUSION_KINDS = 3;

// the left out names of each kind, in the order of exclusion_kind
using exclusion_lists = std::array<std::vector<std::string>, EXCLUSION_KINDS>;

#endif //SETSMITH_EXCLUSION_KIND_H
