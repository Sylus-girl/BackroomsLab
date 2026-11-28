# Backrooms Lab

计算机图形图像处理上机：用 C++ 和 OpenGL 3.3 写的第一人称后室场景。关卡每次启动随机生成，有走廊、岔路、下坡，几何和贴图都是代码算出来的。

![起始走廊](docs/screenshots/01_起始走廊.png)

## 环境

Windows 10/11 x64，Visual Studio 2022，显卡要支持 OpenGL 3.3 以上。

用到的库是 GLFW 3.5.1、GLAD（GL 3.3 core loader）和 GLM 0.9.8.5。这三样连同编译好的 glfw3.lib 都放在 `third_party/OpenGL` 里，克隆下来不用再装。

工程里 `OPENGL_ROOT` 宏按这个顺序找依赖：

1. 环境变量 `OPENGL_ROOT`
2. `D:\OpenGL`（按课程《环境搭建》文档搭过的话就是它）
3. 仓库里的 `third_party\OpenGL`

## 编译

VS2022 打开 `BackroomsLab.sln`，平台选 x64，配置 Debug 或 Release，Ctrl+F5 运行。工作目录设的是项目根目录，工程里已经配好。

命令行参数：

- `--seed N` 指定随机种子，看固定的那一层
- `--shots` 自动跑七个机位截图，存到 `screenshots/`
- `--selftest` 检查关卡连通性、沿路走一遍看碰撞，再测帧率

## 操作

WASD 移动，鼠标转视角，Shift 加速，Esc 退出。
F12 截图，F 把闪烁的灯调稳，R 重新生成一层，M 开关小地图。

## 目录

```
BackroomsLab
├─ BackroomsLab.sln / BackroomsLab.vcxproj
├─ src
│  ├─ main.cpp            窗口、输入、相机、渲染、小地图、截图、自检
│  ├─ Level.h / .cpp      迷宫生成、高度与坡道、几何、灯、碰撞
│  ├─ Procedural.h / .cpp 程序化纹理
│  ├─ Shader.h            课程给的头文件
│  ├─ Camera.h            课程给的头文件
│  └─ glad.c
├─ shaders                scene、decal、overlay、post 四套 vert+frag
├─ third_party/OpenGL     GLFW 头文件和 glfw3.lib、GLAD、GLM
├─ docs                   说明文档和截图
└─ screenshots            运行时截图输出
```

## 实现

关卡是 DFS 回溯生成的迷宫，再随机打通几处墙、挖四条长走廊，所以走廊多、有岔路也有死胡同。高度按出生点的 BFS 距离算，走出去一段开始下坡，最深处整片下沉两米多；墙、地、天花板共用顶点高度，坡上没有台阶。

墙纸、地毯、天花板、灯罩和地上的脚印都是启动时用可平铺噪声算出来的，工程里没有任何图片、模型或音频文件。着色器是四套八个独立文件，运行时从磁盘读，没有写死在代码里。

灯四十盏左右，有稳的、闪的、坏的，最深处的死胡同里还有一盏应急红灯。每帧只把离相机最近的十六盏送进着色器，所以走廊深处会自然黑下去。雾用的是 exp 雾。

## 踩过的坑

Debug 和 Release 要链对应版本的 glfw3.lib（/MDd 和 /MD），混着用会报 LNK2038。

源码存成 UTF-8，工程加了 /utf-8，控制台还要 SetConsoleOutputCP(65001)，不然中文输出是乱码。

高 DPI 缩放下窗口尺寸和 glReadPixels 拿到的像素数对不上，截图以 glfwGetFramebufferSize 为准。

## 截图

- [起始走廊](docs/screenshots/01_起始走廊.png)
- [荧光灯下](docs/screenshots/02_荧光灯下.png)
- [下坡](docs/screenshots/03_下坡.png)
- [岔路口](docs/screenshots/04_岔路口.png)
- [应急红灯](docs/screenshots/05_应急红灯.png)
- [湿脚印](docs/screenshots/06_湿脚印.png)
- [长走廊](docs/screenshots/07_长走廊.png)

说明文档在 `docs/项目说明.docx`。
