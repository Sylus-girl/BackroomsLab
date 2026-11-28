# Backrooms Lab —— 第一人称低恐“后室”场景

> 计算机图形图像处理上机作业 · C++ / OpenGL 3.3 Core / GLFW / GLAD / GLM
>
> 全部几何由代码生成，全部纹理在运行时由算法生成，不使用任何外部图片、模型或音频文件；
> 顶点与片元着色器均为独立的 `.vert` / `.frag` 文件，运行时从磁盘读取并编译。

![起始走廊](docs/screenshots/01_起始走廊.png)

## 1. 环境要求

| 项目 | 版本 / 说明 |
| --- | --- |
| 操作系统 | Windows 10 / 11 (x64) |
| IDE | Visual Studio 2022（v143 工具集） |
| 图形 API | OpenGL 3.3 Core（需显卡驱动支持 OpenGL 3.3 及以上） |
| 依赖库 | GLFW 3.4+、GLAD（OpenGL 3.3 core loader）、GLM 0.9.8.5 |

依赖库有两种来源，工程按下面的顺序自动选择（见 `BackroomsLab.vcxproj` 的 `OPENGL_ROOT` 宏）：

1. 环境变量 `OPENGL_ROOT`（若设置）；
2. `D:\OpenGL`（按《环境搭建》文档搭好的本机路径，若存在）；
3. 仓库自带的 `third_party\OpenGL`（克隆下来即可编译，无需任何配置）。

`D:\OpenGL` / `third_party\OpenGL` 的结构相同：

```
D:\OpenGL
├─ include
│  ├─ GLFW\            GLFW 头文件
│  ├─ glad\glad.h      GLAD 生成的头文件
│  ├─ KHR\khplatform.h
│  └─ glm\             GLM 头文件
└─ libs
   ├─ glfw3.lib            Debug 构建产物（/MDd）
   └─ release\glfw3.lib    Release 构建产物（/MD）
```

如果你的依赖放在别的路径，**设置环境变量 `OPENGL_ROOT`**（或在 VS 的“属性管理器”里改
`OPENGL_ROOT` 用户宏）即可，工程文件已经用 `$(OPENGL_ROOT)` 引用，不需要改工程。

## 2. 编译与运行

1. 双击 `BackroomsLab.sln` 用 VS2022 打开；
2. 平台选择 **x64**，配置选 **Debug** 或 **Release**；
3. `Ctrl + F5` 运行（工作目录需为项目根目录 `D:\BackroomsLab`，工程已默认配置好）。

命令行参数（可选）：

| 参数 | 作用 |
| --- | --- |
| `--shots` | 自动巡场，把 7 个机位的截图写入 `screenshots/`（固定随机种子，便于复现） |
| `--selftest` | 自检：连通性、沿路径行走 663 米的碰撞/高度约束、渲染性能、点光源数量 |
| `--seed N` | 指定关卡随机种子 |

## 3. 操作

| 按键 | 功能 |
| --- | --- |
| `W` `A` `S` `D` | 前后左右移动 |
| 鼠标 | 转动视角（第一人称） |
| `Shift` | 加速 |
| `Esc` | 退出 |
| `F12` | 截图（BMP，存放在 `screenshots/`） |
| `F` | 减弱灯光闪烁（不适时可关闭） |
| `R` | 重新随机生成一层关卡 |
| `M` | 开关右上角小地图 |

## 4. 目录结构

```
BackroomsLab
├─ BackroomsLab.sln / BackroomsLab.vcxproj    VS2022 工程
├─ src
│  ├─ main.cpp          窗口、输入、相机、渲染流程、小地图、截图、自检
│  ├─ Level.h / .cpp    随机迷宫、高程与坡道、几何合并、荧光灯、碰撞查询
│  ├─ Procedural.h/.cpp 程序化纹理生成（墙纸/地毯/天花板/灯罩/脚印）
│  ├─ Shader.h          着色器编译封装（课程提供）
│  ├─ Camera.h          第一人称相机（课程提供）
│  └─ glad.c            GLAD loader
├─ shaders
│  ├─ scene.vert / scene.frag      场景（多光源 + 雾 + 色调映射）
│  ├─ decal.vert / decal.frag      地面贴花（脚印）
│  ├─ overlay.vert / overlay.frag  2D 叠加层（小地图）
│  └─ post.vert / post.frag        全屏后期（暗角 + 颗粒）
├─ docs
│  ├─ 项目说明.docx      设计说明文档
│  └─ screenshots/       场景截图
├─ third_party/OpenGL    自带的 GLFW 头文件 + glfw3.lib(Debug/Release) + GLAD + GLM
├─ tools                 文档生成与截图辅助脚本
└─ screenshots/          运行时截图输出目录
```

## 5. 从零搭建环境（与《环境搭建》文档对应）

1. 解压 `glfw-3.4.zip`，在其目录下新建 `build`；
2. 安装 CMake（Windows x64 installer）；
3. 打开 `cmake-gui`：`Where is the source code` = glfw 解压目录，`Where to build the binaries` = `build` 目录；
4. `Configure` → 选择 `Visual Studio 17 2022` / `x64` → `Finish`；
5. 出现 `Configuring done` 后点 `Generate`；
6. 出现 `Generating done` 后点 `Open Project`，VS2022 打开 GLFW 解决方案；
7. 构建解决方案（Debug 与 Release 各构建一次）；
8. 进入 `build/src/Debug/`，复制 `glfw3.lib`；
9. 新建 `D:\OpenGL`，下设 `include` 与 `libs`：`libs\glfw3.lib` 放 Debug 库，
   `libs\release\glfw3.lib` 放 Release 库；`include` 中放入 `GLFW/`；
10. 在 <https://glad.dav1d.de/> 生成 GL 3.3 / core / 勾选 loader 的 glad 包（或使用课程提供的
    `glad.zip`），把 `include/glad`、`include/KHR` 放入 `D:\OpenGL\include`；
11. VS 新建空项目 → 右键“属性”：
    - `VC++ 目录 → 包含目录`：`D:\OpenGL\include`
    - `VC++ 目录 → 库目录`：`D:\OpenGL\libs`
    - `链接器 → 输入 → 附加依赖项`：`glfw3.lib`、`opengl32.lib`（另加 `gdi32.lib;user32.lib;shell32.lib`）
12. 把 `glad.c` 加入“源文件”，新建 `main.cpp`，能显示一个黑窗口即环境可用；
13. 解压 `glm-0.9.8.5.zip` 得到 `glm` 文件夹，把其父目录加入包含目录，验证输出 `2 1 0 1`；
14. 项目 → 导出模板（可选）。

> 说明：仓库已自带这些依赖（`third_party/OpenGL`），只需完成上面第 1~14 步来**验证**环境搭建，
> 日常编译/交给老师复现时不必重复搭建。若要换成自己搭的路径，设置环境变量 `OPENGL_ROOT` 即可。

> 常见坑：
> - Debug 程序必须链接 Debug 版 `glfw3.lib`（/MDd），Release 必须链接 Release 版（/MD），否则会报
>   `LNK2038 RuntimeLibrary mismatch`；
> - 工程使用 `/utf-8` 编译选项，源码中的中文注释/输出才不会乱码；
> - 高 DPI 缩放下窗口尺寸与截图像素不一致，属正常现象（`glfwGetFramebufferSize` 才是真实像素）。

## 6. 约束自查

| 约束 | 实现 |
| --- | --- |
| 禁止游戏引擎 / 渲染框架 / 模型加载库 | 仅 GLFW + GLAD + GLM + OpenGL |
| 着色器必须是独立 `.vert`/`.frag` 文件 | `shaders/` 下 8 个文件，`Shader.h` 用 `ifstream` 读取，无内联 GLSL |
| 几何由代码生成 | `Level.cpp` 逐格生成墙面/地面/天花板/灯板/脚印顶点 |
| 纹理在运行时算法生成 | `Procedural.cpp`：可平铺 value noise + fBm 生成墙纸/地毯/天花板/灯罩/脚印 |
| 每次启动随机布局，≥6 条走廊、多转角、≥1 分支、有坡有平地、连通 | 随机种子 + DFS 迷宫 + 4 条长直走廊；实测 88 走廊段 / 28 转角 / 19 分支 / 53 坡道格 |
| 第一人称 + WASD，不能穿墙/掉出地面/穿顶 | 轴分离碰撞 + 地面高度插值；`--selftest` 行走 663 米 0 违规 |
| 雾 | `scene.frag` 指数雾 |
| ≥2 个来源明确的点光源、按距离衰减 | 40 盏荧光灯（灯板位置即光源位置），每帧取最近 16 盏，`1/(1+0.22d+0.22d²)` |
| 标题栏显示 FPS 与相机坐标 | 每 0.25 秒刷新 |
| 右上角俯视小地图 | `drawMinimap()`，显示墙体/坡道高度/灯/朝向 |
| 禁止强闪、血腥肢体 | 闪烁只作用于单灯且平滑过渡，可 `F` 关闭；无血腥、无怪物、无跳脸 |

## 7. 运行截图

| | |
| --- | --- |
| ![荧光灯下](docs/screenshots/02_荧光灯下.png) | ![下坡](docs/screenshots/03_下坡.png) |
| ![岔路口](docs/screenshots/04_岔路口.png) | ![应急红灯](docs/screenshots/05_应急红灯.png) |
| ![湿脚印](docs/screenshots/06_湿脚印.png) | ![长走廊](docs/screenshots/07_长走廊.png) |

更多说明见 [docs/项目说明.docx](docs/项目说明.docx)。
