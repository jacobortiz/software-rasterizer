#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "framebuffer.h"

#include <iostream>
#include <cmath>
#include <utility>
#include <algorithm>
#include <array>
#include <sstream>
#include <limits>
#include <cmath>

struct Vec2i {
    int x, y;
};

struct Vec2 {
    float u, v;
};

struct Vec3 {
    float x, y, z;
};

struct Vec4 {
    float x, y, z, w;
};

struct Mat4 {
    float m[4][4];
};

struct Model {
    std::vector<Vec3> vertices;
    std::vector<Vec3> normals;
    std::vector<Vec2> uvs;
    std::vector<std::array<int, 3>> faces; // 3 vertex indices per triangle
    std::vector<std::array<int, 3>> face_normals; // normal indices
    std::vector<std::array<int, 3>> face_uvs;
};

struct Vertex {
    Vec2i pos;
    float z;
    Vec2 uv;
    float brightness;
};

struct Texture {
    const unsigned char* data;
    int width, height;
};

Model load_obj(const std::string& path) {
    Model model;
    std::ifstream file(path);

    if (!file.is_open()) {
        std::cerr << "failed to open " << path << "\n";
        return model;
    }

    std::string line;
    while (std::getline(file, line)) {
        std::istringstream iss(line);
        // read from iss here
        std::string word;
        iss >> word;
        if (word == "v") {
            Vec3 vec;
            iss >> vec.x >> vec.y >> vec.z;   // read first
            model.vertices.push_back(vec);    // then store
        }
        else if (word == "vn") {
            Vec3 vec;
            iss >> vec.x >> vec.y >> vec.z;
            model.normals.push_back(vec);
        }
        else if (word == "f") {
            std::array<int, 3> face;
            std::array<int, 3> face_normal;
            std::array<int, 3> face_uv;
            
            for (int i = 0; i < 3; i++) {
                int v, t, n;
                char slash;
                iss >> v >> slash >> t >> slash >> n;
                face[i] = v - 1;
                face_normal[i] = n - 1;
                face_uv[i] = t - 1;
            }

            model.faces.push_back(face);
            model.face_normals.push_back(face_normal);
            model.face_uvs.push_back(face_uv);
        }
        else if (word == "vt") {
            Vec2 uv;
            iss >> uv.u >> uv.v;

            model.uvs.push_back(uv);
        }
    }

    return model;
}

// naive implementation
void draw_line_float(Framebuffer& fb, int x0, int y0, int x1, int y1, Color c) {
    
    const bool steep = std::abs(y1 - y0) > std::abs(x1 - x0);
    if (steep) {
        std::swap(x0, y0);
        std::swap(x1, y1);
    }

    // draw from left to right
    if (x0 > x1) {
        std::swap(x0, x1);
        std::swap(y0, y1);
    }

    if (x0 == x1) {
        if (steep) fb.set_pixel(y0, x0, c);
        else fb.set_pixel(x0, y0, c);
        return;
    }

    for (int x = x0; x <= x1; ++x) {
        const float t = static_cast<float>(x - x0) / static_cast<float>(x1 - x0);
        const int y = static_cast<int>(std::round(y0 + t * (y1 - y0)));

        if (steep) fb.set_pixel(y, x, c);
        else fb.set_pixel(x, y, c);
    }
}

// bresenham's line algorithm
void draw_line(Framebuffer& fb, int x0, int y0, int x1, int y1, Color c) {
    const bool steep = std::abs(y1 - y0) > std::abs(x1 - x0);
    if (steep) {
        std::swap(x0, y0);
        std::swap(x1, y1);
    }

    // draw from left to right
    if (x0 > x1) {
        std::swap(x0, x1);
        std::swap(y0, y1);
    }

    if (x0 == x1) {
        if (steep) fb.set_pixel(y0, x0, c);
        else fb.set_pixel(x0, y0, c);
        return;
    }

    // true line rise
    const int dx = x1 - x0;
    const int dy = std::abs(y1 - y0);

    const int y_step = y1 > y0 ? 1 : - 1;

    int error2 = 0;
    int y = y0;

    for (int x = x0; x <= x1; ++x) {
        if (steep) fb.set_pixel(y, x, c);
        else fb.set_pixel(x, y, c);

        error2 += 2 * dy;
        if (error2 > dx) {
            y += y_step;
            error2 -= 2 * dx;
        }
    }
}

int edge(Vec2i a, Vec2i b, Vec2i p) {
    return (b.x - a.x)* (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
}

// return texture's color at uv
Color sample(const Texture& tex, float u, float v) {
    int x = static_cast<int>(u * (tex.width - 1));
    int y = static_cast<int>(v * (tex.height - 1));

    x = std::clamp(x, 0, tex.width - 1);
    y = std::clamp(y, 0, tex.height - 1);

    const std::size_t index = (static_cast<std::size_t>(y) * tex.width + x) * 3;
    return { tex.data[index], tex.data[index + 1], tex.data[index + 2] };
}

void draw_triangle(Framebuffer& fb, std::vector<float>& depth, const Texture& tex, Vertex a, Vertex b, Vertex c) {
    // box's left edge is the smallest of 3 x values, 
    int min_x = std::max(0, std::min({ a.pos.x, b.pos.x, c.pos.x }));
    int max_x = std::min(fb.width() - 1, std::max({ a.pos.x, b.pos.x, c.pos.x }));

    int min_y = std::max(0, std::min({ a.pos.y, b.pos.y, c.pos.y }));
    int max_y = std::min(fb.height() - 1, std::max({ a.pos.y, b.pos.y, c.pos.y }));

    int area = edge(a.pos, b.pos, c.pos);
    if (area == 0) return;
    if (area < 0) {
        std::swap(b, c);
        area = -area;
    }

    for (int y = min_y; y <= max_y; ++y) {
        for (int x = min_x; x <= max_x; ++x) {
            int e1 = edge(a.pos, b.pos, { x, y }); // weight for c
            int e2 = edge(b.pos, c.pos, { x, y }); // weight for a
            int e3 = edge(c.pos, a.pos, { x, y }); // weight for b

            if (e1 >= 0 && e2 >= 0 && e3 >= 0) {
                const float wa = static_cast<float>(e2) / area;
                const float wb = static_cast<float>(e3) / area;
                const float wc = static_cast<float>(e1) / area;

                const float z = wa * a.z + wb * b.z + wc * c.z;
                const std::size_t index = static_cast<std::size_t>(y) * fb.width() + x;

                if (z > depth[index]) {
                    depth[index] = z;

                    const float u = wa * a.uv.u + wb * b.uv.u + wc * c.uv.u;
                    const float v = wa * a.uv.v + wb * b.uv.v + wc * c.uv.v;
                    const float brightness = wa * a.brightness + wb * b.brightness + wc * c.brightness;

                    const Color texel = sample(tex, u, v);

                    fb.set_pixel(x, y, { static_cast<std::uint8_t>(texel.r * brightness),
                                         static_cast<std::uint8_t>(texel.g * brightness),
                                         static_cast<std::uint8_t>(texel.b * brightness) });
                }

            }
        }
    }
}

Vec2i to_screen(const Vec3& v, int width, int height) {
    const int x = static_cast<int>((v.x + 1) * (width - 1) / 2.0f);
    const int y = static_cast<int>((v.y + 1) * (height - 1) / 2.0f);
    return { x, y };
}

static Vec3 operator-(const Vec3& a, const Vec3& b) {
    return { a.x - b.x, a.y - b.y, a.z - b.z };
}

Vec3 cross(const Vec3& a, const Vec3& b) {
    return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

float dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 normalize(const Vec3& v) {
    const float length = std::sqrt(dot(v, v));
    return { v.x / length, v.y / length, v.z / length };
}

Mat4 identity() {
    Mat4 result = {};
    for (int i = 0; i < 4; ++i) {
        result.m[i][i] = 1.0f;
    }

    return result;
}

Vec4 operator*(const Mat4& m, const Vec4& v) {
    Vec4 result{};

    result.x = m.m[0][0] * v.x + m.m[0][1] * v.y + m.m[0][2] * v.z + m.m[0][3] * v.w;
    result.y = m.m[1][0] * v.x + m.m[1][1] * v.y + m.m[1][2] * v.z + m.m[1][3] * v.w;
    result.z = m.m[2][0] * v.x + m.m[2][1] * v.y + m.m[2][2] * v.z + m.m[2][3] * v.w;
    result.w = m.m[3][0] * v.x + m.m[3][1] * v.y + m.m[3][2] * v.z + m.m[3][3] * v.w;

    return result;
}

Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 result {};

    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += a.m[i][k] * b.m[k][j];
            }
            result.m[i][j] = sum;
        }
    }

    return result;
}

Mat4 rotation_y(float angle) {
    Mat4 result = identity();

    const float c = std::cos(angle);
    const float s = std::sin(angle);

    result.m[0][0] = c;
    result.m[0][2] = s;

    result.m[2][0] = -s;
    result.m[2][2] = c;
    

    return result;
}

Vec3 transform(const Mat4& m, const Vec3& v) {
    const Vec4 result = m * Vec4{ v.x, v.y, v.z, 1.0f };
    return { result.x / result.w, result.y / result.w, result.z / result.w };
}

Mat4 projection(float d) {
    Mat4 result = identity();
    result.m[2][3] = 1 - result.m[2][2] / d;
    return result;
}

Mat4 viewport(int width, int height) {
    const float half_w = (width - 1) / 2.0f;
    const float half_h = (height - 1) / 2.0f;

    Mat4 result = identity();
    result.m[0][0] = half_w;
    result.m[0][3] = half_w;

    result.m[1][1] = half_h;
    result.m[1][3] = half_h;

    return result;
}

float shade_corner(const Mat4& rotation, const Vec3& normal, const Vec3& light) {
    const Vec3 n = transform(rotation, normal);
    return std::max(0.0f, dot(n, light));
}

const float camera_distance = 2.0f;

int main() {
    const int width = 800, height = 600;
    const Color white{ 255, 255, 255 };
    Framebuffer fb(width, height);
    fb.clear({ 20, 20, 30 });

    Model model = load_obj("diablo3_pose.obj");
    std::vector<float> depth(width * height, -std::numeric_limits<float>::infinity());

    stbi_set_flip_vertically_on_load(true);
    int tex_w, tex_h, tex_channels;
    unsigned char* texture = stbi_load("diablo3_pose_diffuse.tga", &tex_w, &tex_h, &tex_channels, 3);

    const Texture tex{ texture, tex_w, tex_h };

    if (!texture) {
        std::cerr << "failed to load texture\n";
        return 1;
    }
    else {
        std::cout << "loaded texture\n";
    }

    for (const Vec3& v : model.vertices) {
        // convert x, y to pixel coordinates
        const int x = static_cast<int>((v.x + 1) * (width - 1) / 2.0f);
        const int y = static_cast<int>((v.y + 1) * (height - 1) / 2.0f);
        fb.set_pixel(x, y, { 255, 255, 255 });
    }

    const Vec3 light{ 0.0f, 0.0f, 1.0f };
    const float angle = 30 * 3.14159f / 180.0f;

    const Mat4 rotation = rotation_y(angle);
    const Mat4 proj = projection(camera_distance);
    const Mat4 screen = viewport(width, height) * proj * rotation;

    for (std::size_t i = 0; i < model.faces.size(); ++i) {
        const auto& face = model.faces[i];
        const auto& face_normal = model.face_normals[i];
        const auto& face_uv = model.face_uvs[i];

        const Vec3 v0 = transform(rotation, model.vertices[face[0]]);
        const Vec3 v1 = transform(rotation, model.vertices[face[1]]);
        const Vec3 v2 = transform(rotation, model.vertices[face[2]]);

        Vec3 normal = normalize(cross(v1 - v0, v2 - v0));
        float brightness = dot(normal, light);
        if (brightness < 0) {
            continue;
        }

        // lighting for first corner
        //const Vec3 n0 = transform(rotation, model.normals[face_normal[0]]);
        //const float b0 = std::max(0.0f, dot(n0, light));

        //const Color c0 = shade_corner(rotation, model.normals[face_normal[0]], light);
        //const Color c1 = shade_corner(rotation, model.normals[face_normal[1]], light);
        //const Color c2 = shade_corner(rotation, model.normals[face_normal[2]], light);

        const Vec3 s0 = transform(screen, model.vertices[face[0]]);
        const Vec3 s1 = transform(screen, model.vertices[face[1]]);
        const Vec3 s2 = transform(screen, model.vertices[face[2]]);

        const Vec2i p0{ static_cast<int>(s0.x), static_cast<int>(s0.y) };
        const Vec2i p1{ static_cast<int>(s1.x), static_cast<int>(s1.y) };
        const Vec2i p2{ static_cast<int>(s2.x), static_cast<int>(s2.y) };

        const Vertex a{ p0, s0.z, model.uvs[face_uv[0]],
                        shade_corner(rotation, model.normals[face_normal[0]], light) };

        const Vertex b{ p1, s1.z, model.uvs[face_uv[1]],
                shade_corner(rotation, model.normals[face_normal[1]], light) };

        const Vertex c{ p2, s2.z, model.uvs[face_uv[2]],
            shade_corner(rotation, model.normals[face_normal[2]], light) };

        draw_triangle(fb, depth, tex, a, b, c);
    }

    //// Proof that pixels reach the file: red grows to the right, green grows upward.
    //for (int y = 0; y < height; ++y)
    //    for (int x = 0; x < width; ++x)
    //        fb.set_pixel(x, y, {static_cast<std::uint8_t>(255 * x / (width - 1)),
    //                            static_cast<std::uint8_t>(255 * y / (height - 1)), 60});

    //// Test pattern for draw_line: a fan of lines from the centre in all
    //// directions. When your line code is right you get an even white starburst.
    //const Color white{255, 255, 255};
    //const int cx = width / 2, cy = height / 2;
    //for (int x = 0; x < width; x += 40) {
    //    draw_line(fb, cx, cy, x, 0, white);
    //    draw_line(fb, cx, cy, x, height - 1, white);
    //}
    //for (int y = 0; y < height; y += 40) {
    //    draw_line(fb, cx, cy, 0, y, white);
    //    draw_line(fb, cx, cy, width - 1, y, white);
    //}

    if (!fb.write_bmp("output.bmp")) {
        std::cerr << "failed to write output.bmp\n";
        return 1;
    }
    std::cout << "wrote output.bmp\n";
}
