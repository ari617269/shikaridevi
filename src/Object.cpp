// shape_triangulator_single_file.cpp
//
// Single-file implementation that:
//  - Parses a simple custom ".shape" file format (fallback loader)
//  - Optionally integrates with SVG++ if compiled with -DUSE_SVGPP
//  - Flattens curves (quadratic / cubic) into polylines
//  - Triangulates polygons using mapbox/earcut.hpp
//  - Produces std::vector<Vertex> where vertices are grouped in triples (triangles)
//
// Build notes:
//  - Requires a C++17 compiler.
//  - Include mapbox/earcut.hpp in your include path (https://github.com/mapbox/earcut.hpp).
//  - To enable SVG++ support (recommended for real SVG files):
//      - Install/include svgpp and compile with -DUSE_SVGPP and point include path appropriately.
//      - The SVG++ parts are guarded by #ifdef USE_SVGPP.
//  - Example compile (no svgpp):
//      g++ -std=c++17 -O2 shape_triangulator_single_file.cpp -o shape_tri
//
// Example usage:
//   ./shape_tri myshape.shape
//
// Example .shape format (simple, human-readable)
// bbox 100 50 300 200
// path fill 1 0 0 1
// M 10 10
// L 200 20
// L 180 150
// Z
//
// path fill 0 1 0 0.5
// M 40 40
// Q 150 0 260 40
// Q 150 100 40 40
// Z
//

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <array>
#include <cstdint>
#include <cmath>
#include <cstring>

 // Earcut: ensure this header is available in include path
#include "earcut.hpp"
#include "common.h"

// If you want SVG++ parsing, define USE_SVGPP and ensure svgpp headers are available.
// #define USE_SVGPP
#ifdef USE_SVGPP
// The exact include and usage may vary depending on svgpp version & installation.
// You may need to adjust include paths and traversal policy usage.
#include <svgpp/svgpp.hpp>
#include <svgpp/document.hpp>
#include <svgpp/attribute.hpp>
#include <svgpp/adapter/rapidxml.hpp>
#endif

// -----------------------------
// Basic data types
// -----------------------------
struct Point  { float x, y; };
struct BoundingBox { float x, y, width, height; };

struct PathCommand {
    enum Type { M, L, Q, C, Z } type;
    float v[8]; // coordinates storage: M/L -> v[0],v[1]; Q -> v[0..3]; C -> v[0..5]
};

struct Path {
    Color fill{1,1,1,1};
    std::vector<PathCommand> commands;
};

// -----------------------------
// ShapeTriangulator
// -----------------------------
class ShapeTriangulator {
public:
    ShapeTriangulator() = default;

    void setBoundingBox(const BoundingBox& bb) { box = bb; }
    void addPath(const Path& p) { paths.push_back(p); }

    // Fallback simple .shape loader (human-readable, easy to generate)
    // See file format in the file header comments.
    bool loadFromShapeFile(const std::string& filePath) {
        std::ifstream ifs(filePath);
        if (!ifs.is_open()) return false;
        std::string line;
        Path currentPath;
        bool inPath = false;

        while (std::getline(ifs, line)) {
            // trim leading/trailing
            auto l = trim(line);
            if (l.empty()) continue;
            std::istringstream ss(l);
            std::string token;
            ss >> token;
            if (token == "bbox") {
                BoundingBox bb;
                ss >> bb.x >> bb.y >> bb.width >> bb.height;
                setBoundingBox(bb);
                continue;
            }
            if (token == "path") {
                if (inPath) {
                    addPath(currentPath);
                    currentPath = Path();
                }
                inPath = true;
                std::string fillTok;
                ss >> fillTok; // expect "fill"
                if (fillTok == "fill") {
                    ss >> currentPath.fill.r >> currentPath.fill.g >> currentPath.fill.b >> currentPath.fill.a;
                } else {
                    // default color remains
                }
                continue;
            }
            // Path commands
            if (token == "M" || token == "L") {
                float x, y; ss >> x >> y;
                PathCommand c; c.type = (token=="M")?PathCommand::M:PathCommand::L;
                std::memset(c.v,0,sizeof(c.v));
                c.v[0] = x; c.v[1] = y;
                currentPath.commands.push_back(c);
            } else if (token == "Q") {
                float cx,cy,x,y; ss >> cx >> cy >> x >> y;
                PathCommand c; c.type = PathCommand::Q; std::memset(c.v,0,sizeof(c.v));
                c.v[0]=cx; c.v[1]=cy; c.v[2]=x; c.v[3]=y;
                currentPath.commands.push_back(c);
            } else if (token == "C") {
                float cx1,cy1,cx2,cy2,x,y; ss >> cx1>>cy1>>cx2>>cy2>>x>>y;
                PathCommand c; c.type = PathCommand::C; std::memset(c.v,0,sizeof(c.v));
                c.v[0]=cx1; c.v[1]=cy1; c.v[2]=cx2; c.v[3]=cy2; c.v[4]=x; c.v[5]=y;
                currentPath.commands.push_back(c);
            } else if (token == "Z") {
                PathCommand c; c.type = PathCommand::Z; std::memset(c.v,0,sizeof(c.v));
                currentPath.commands.push_back(c);
            } else {
                // Unknown token: ignore
            }
        }
        if (inPath) addPath(currentPath);
        return true;
    }

#ifdef USE_SVGPP
    // Note: This is a skeleton showing how you could hook into SVG++.
    // SVG++ API is flexible and can be used in several ways (rapidxml adapter, etc.)
    // You may need to adapt this to your svgpp installation/version.
    bool loadFromSVG(const std::string& filePath) {
        // This function is intentionally illustrative. Real integration may require
        // more code (setting up parser policies, attribute extraction, fill/tranforms, etc.)
        // If you want a ready-to-run svgpp example, use the svgpp docs and adapt the callbacks below.
        //
        // For many simple use cases, using the fallback .shape format is faster.
        //
        // Return false for now to indicate this illustrative path is not implemented here.
        (void)filePath;
        return false;
    }
#endif

    // Build — perform full pipeline: flatten -> triangulate -> produce vertices
    void build() {
        vertices.clear();
        flattened.clear();

        // flatten each path
        for (const auto &p : paths) {
            FlatPath fp = flattenPath(p);
            if (fp.contour.size() >= 3) flattened.push_back(std::move(fp));
        }

        // triangulate each flattened path with earcut
        for (const auto &fp : flattened) {
            triangulateFlatPath(fp);
        }

        // apply bounding box translation
        applyBoundingBoxTransform();
    }

    const std::vector<Vertex>& getVertices() const { return vertices; }

private:
    BoundingBox box{0,0,0,0};
    std::vector<Path> paths;

    struct FlatPath { Color fill; std::vector<Point> contour; };
    std::vector<FlatPath> flattened;
    std::vector<Vertex> vertices;

    // -----------------------------
    // Helpers: trimming
    // -----------------------------
    static inline std::string trim(const std::string &s) {
        size_t a = 0;
        while (a < s.size() && std::isspace((unsigned char)s[a])) ++a;
        size_t b = s.size();
        while (b > a && std::isspace((unsigned char)s[b-1])) --b;
        return s.substr(a, b-a);
    }

    // -----------------------------
    // Flatten path (curve sampling)
    // -----------------------------
    FlatPath flattenPath(const Path& p) {
        FlatPath out; out.fill = p.fill;
        Point current{0,0}, start{0,0};
        bool haveCurrent = false;

        for (const auto &cmd : p.commands) {
            switch (cmd.type) {
                case PathCommand::M: {
                    Point pt{cmd.v[0], cmd.v[1]}; current = pt; start = pt; haveCurrent = true;
                    out.contour.push_back(pt);
                    break;
                }
                case PathCommand::L: {
                    Point pt{cmd.v[0], cmd.v[1]}; current = pt; haveCurrent = true;
                    out.contour.push_back(pt);
                    break;
                }
                case PathCommand::Q: {
                    if (!haveCurrent) break;
                    Point c{cmd.v[0], cmd.v[1]}; Point end{cmd.v[2], cmd.v[3]};
                    flattenQuadratic(current, c, end, out.contour);
                    current = end; haveCurrent = true;
                    break;
                }
                case PathCommand::C: {
                    if (!haveCurrent) break;
                    Point c1{cmd.v[0], cmd.v[1]}; Point c2{cmd.v[2], cmd.v[3]}; Point end{cmd.v[4], cmd.v[5]};
                    flattenCubic(current, c1, c2, end, out.contour);
                    current = end; haveCurrent = true;
                    break;
                }
                case PathCommand::Z: {
                    // close by pushing start if not already
                    if (!out.contour.empty()) {
                        // ensure last point equals start (allow small epsilon)
                        const Point &last = out.contour.back();
                        if (std::fabs(last.x - start.x) > 1e-6f || std::fabs(last.y - start.y) > 1e-6f) {
                            out.contour.push_back(start);
                        }
                    }
                    current = start; haveCurrent = true;
                    break;
                }
            }
        }

        return out;
    }

    void flattenQuadratic(const Point& p0, const Point& c, const Point& p1, std::vector<Point>& out, int segments = 16) {
        for (int i = 1; i <= segments; ++i) {
            float t = float(i) / float(segments);
            float u = 1.0f - t;
            float x = u*u*p0.x + 2*u*t*c.x + t*t*p1.x;
            float y = u*u*p0.y + 2*u*t*c.y + t*t*p1.y;
            out.push_back(Point{x,y});
        }
    }

    void flattenCubic(const Point& p0, const Point& c1, const Point& c2, const Point& p1, std::vector<Point>& out, int segments = 20) {
        for (int i = 1; i <= segments; ++i) {
            float t = float(i) / float(segments);
            float u = 1.0f - t;
            float x = u*u*u*p0.x + 3*u*u*t*c1.x + 3*u*t*t*c2.x + t*t*t*p1.x;
            float y = u*u*u*p0.y + 3*u*u*t*c1.y + 3*u*t*t*c2.y + t*t*t*p1.y;
            out.push_back(Point{x,y});
        }
    }

    // -----------------------------
    // Triangulate flat path with earcut
    // -----------------------------
    void triangulateFlatPath(const FlatPath& fp) {
        if (fp.contour.size() < 3) return;

        // Convert to earcut coordinate type: array<double,2>
        using Coord = std::array<double,2>;
        std::vector<std::vector<Coord>> polygon;
        polygon.emplace_back();
        polygon[0].reserve(fp.contour.size());

        for (const auto &pt : fp.contour) {
            polygon[0].push_back({static_cast<double>(pt.x), static_cast<double>(pt.y)});
        }

        std::vector<uint32_t> indices = mapbox::earcut<uint32_t>(polygon);

        // Build vertices (grouped triples)
        for (size_t i = 0; i + 2 < indices.size(); i += 3) {
            const Coord &a = polygon[0][indices[i]];
            const Coord &b = polygon[0][indices[i+1]];
            const Coord &c = polygon[0][indices[i+2]];
            vertices.push_back(Vertex{static_cast<float>(a[0]), static_cast<float>(a[1]), fp.fill});
            vertices.push_back(Vertex{static_cast<float>(b[0]), static_cast<float>(b[1]), fp.fill});
            vertices.push_back(Vertex{static_cast<float>(c[0]), static_cast<float>(c[1]), fp.fill});
        }
    }

    // -----------------------------
    // Apply bounding box translation
    // -----------------------------
    void applyBoundingBoxTransform() {
        for (auto &v : vertices) {
            v.x += box.x;
            v.y += box.y;
        }
    }
};

class CustomObject {
    public:
        std::vector<Vertex> data;
        CustomObject(std::string path) {
            bool loaded = tri.loadFromShapeFile(path);
            if (loaded) {
                tri.build();
                data = tri.getVertices();
            }
        }
    private:
        ShapeTriangulator tri;
        
};

// -----------------------------
// Main (example usage)
// -----------------------------
/**
int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <file.shape> (use .shape simple format)\n";
        return 1;
    }

    std::string path = argv[1];
    ShapeTriangulator tri;
    bool ok = tri.loadFromShapeFile(path);
    if (!ok) {
#ifdef USE_SVGPP
        // optionally try SVG parser if enabled (not implemented in skeleton)
        std::cerr << "Fallback shape loader failed; SVG++ path loader not implemented in this file.\n";
#else
        std::cerr << "Failed to open or parse file: " << path << "\n";
#endif
        return 1;
    }

    tri.build();
    const auto &verts = tri.getVertices();

    std::cout << "Produced " << (verts.size()/3) << " triangles (" << verts.size() << " vertices)\n";
    for (size_t i = 0; i + 2 < verts.size(); i += 3) {
        const Vertex &a = verts[i], &b = verts[i+1], &c = verts[i+2];
        std::cout << "Triangle " << (i/3) << ":\n";
        std::cout << "  A: ("<< a.x << "," << a.y << ") color(" << a.color.r << ","<<a.color.g<<","<<a.color.b<<","<<a.color.a<<")\n";
        std::cout << "  B: ("<< b.x << "," << b.y << ") color(" << b.color.r << ","<<b.color.g<<","<<b.color.b<<","<<b.color.a<<")\n";
        std::cout << "  C: ("<< c.x << "," << c.y << ") color(" << c.color.r << ","<<c.color.g<<","<<c.color.b<<","<<c.color.a<<")\n";
    }

    return 0;
}
 */