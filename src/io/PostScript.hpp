#pragma once

#include <string>
#include <vector>

#include "core/Model.hpp"

namespace dynadraw {

bool savePolysToPostScript(const std::string& path, const std::vector<Quad>& polys);

}  // namespace dynadraw
