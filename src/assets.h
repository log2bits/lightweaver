#pragma once

#include <string>
#include <string_view>

// absolute path to a file next to the exe, so the working dir does not matter
std::string assetPath(std::string_view relative);
