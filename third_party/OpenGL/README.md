# third_party/OpenGL —— 工程依赖的 OpenGL 库

工程默认按下面的顺序找依赖（见 `BackroomsLab.vcxproj` 里的 `OpenGLRoot` 宏）：

1. 若设置了环境变量 `OPENGL_ROOT`，用它；
2. 若 `D:\OpenGL\include\glad\glad.h` 存在（按《环境搭建》文档搭好的路径），用 `D:\OpenGL`；
3. 否则用仓库内的 `third_party\OpenGL`（本目录）。

这样：自己按文档搭过环境的机器仍用 `D:\OpenGL`；老师/同学直接把仓库克隆下来，无需任何配置即可编译。

```
third_party/OpenGL
├─ include
│  ├─ GLFW\             GLFW 3.5.1 头文件（glfw3.h、glfw3native.h）
│  ├─ glad\glad.h       GLAD 生成的 OpenGL 3.3 core loader 头文件
│  ├─ KHR\khrplatform.h GLAD 附带
│  └─ glm\              GLM 0.9.8.5 头文件（纯头文件库）
└─ libs
   ├─ glfw3.lib         GLFW 3.5.1 Debug 构建（/MDd），供 Debug 配置链接
   └─ release\glfw3.lib GLFW 3.5.1 Release 构建（/MD），供 Release 配置链接
```

## 来源与构建方式

- **GLFW 3.5.1**：官网源码包 `glfw-3.5.1`，用 CMake 4.5.1 生成 `Visual Studio 17 2022 / x64` 工程，
  Debug、Release 各构建一次，取 `build\src\Debug\glfw3.lib` 与 `build\src\Release\glfw3.lib`。
  许可证：zlib/libpng（见 <https://www.glfw.org/license.html>）。
- **GLAD**：课程提供的 `glad.zip`（GL 3.3 / core profile / generate a loader）。
  GLAD 生成的代码为公有领域（MIT）。
- **GLM 0.9.8.5**：课程提供的 `glm-0.9.8.5.zip`。许可证：MIT /  Happy Bunny License。

## 注意

- Debug 配置必须链接 Debug 版 `glfw3.lib`（/MDd），Release 必须链接 Release 版（/MD），
  否则会报 `LNK2038 RuntimeLibrary mismatch`。工程已按配置分别指向 `libs` 与 `libs\release`。
- 这些是第三方库，仅用于本课程作业的编译链接；若要更新版本，按 README 第 5 节重新构建并替换即可。
