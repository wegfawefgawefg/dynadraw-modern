#include "io/PostScript.hpp"

#include <fstream>
#include <iostream>

namespace dynadraw {

bool savePolysToPostScript(const std::string& path, const std::vector<Quad>& polys) {
    std::ofstream out(path, std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        std::cerr << "dynadraw: can't open output file [" << path << "]\n";
        return false;
    }

    out << "%!\n";
    out << (0.25f * 72.0f) << " " << ((11.0f - 0.75f) * 72.0f) << " translate\n";
    out << "-90 rotate\n";
    out << (8.0f * 72.0f) << " " << (8.0f * 72.0f) << " scale\n";
    out << "0.0 setgray\n";

    for (const Quad& quad : polys) {
        out << "newpath\n";
        out << quad.vertices[0].x << " " << quad.vertices[0].y << " moveto\n";
        out << quad.vertices[1].x << " " << quad.vertices[1].y << " lineto\n";
        out << quad.vertices[2].x << " " << quad.vertices[2].y << " lineto\n";
        out << quad.vertices[3].x << " " << quad.vertices[3].y << " lineto\n";
        out << "closepath\n";
        out << "fill\n";
    }

    out << "showpage\n";
    std::cerr << "PostScript saved to " << path << "\n";
    return true;
}

}  // namespace dynadraw
