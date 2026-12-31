# Software Rasterizer

A 3D renderer written from scratch in C++20. It draws a textured, lit 3D model into an image file without using a GPU or any graphics library.

![Rendered model](render.png)

## Features

- Line drawing with Bresenham's algorithm
- Triangle rasterization with edge functions and barycentric coordinates
- Wavefront `.obj` model loading (positions, normals, texture coordinates)
- Depth buffer and back-face culling
- 4x4 matrix pipeline: rotation, perspective projection, viewport
- Smooth shading from per-vertex normals
- Texture mapping

## Build and run

Requires CMake and a C++20 compiler.

```bash
cmake -S . -B build
cmake --build build --config Release
```

Run the program from the project folder, so it can find the model and texture files:

```bash
.\build\Release\rasterizer.exe
```

On Linux and macOS the program is at `./build/rasterizer`.

The result is written to `output.bmp`.

## How it works

1. Load the model's vertices, normals, texture coordinates, and faces from the `.obj` file.
2. Transform each vertex by one combined matrix (rotation, then perspective, then viewport) to get its pixel position and depth.
3. Skip triangles that face away from the camera.
4. For every pixel inside a triangle, blend depth, texture coordinates, and brightness from the three corners using barycentric weights.
5. Keep the pixel only if it is closer than what the depth buffer already holds, and colour it from the texture, darkened by the lighting.

## Credits

- Model and texture (`diablo3_pose`) from the [tinyrenderer](https://github.com/ssloy/tinyrenderer) course by Dmitry V. Sokolov, which this project follows in spirit.
- Image loading by [stb_image](https://github.com/nothings/stb).
