# -*- coding: utf-8 -*-
"""生成《项目说明.docx》"""
import os
from docx import Document
from docx.shared import Pt, Cm, RGBColor
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_BREAK
from docx.enum.table import WD_TABLE_ALIGNMENT
from docx.oxml.ns import qn
from docx.oxml import OxmlElement

ROOT = r"D:\BackroomsLab"
SHOT = os.path.join(ROOT, "docs", "screenshots")
OUT = os.path.join(ROOT, "docs", "项目说明.docx")

BODY_CN = "宋体"
HEAD_CN = "黑体"
MONO = "Consolas"

doc = Document()

# ------------------------------------------------------------------ 页面设置
sec = doc.sections[0]
sec.page_width = Cm(21.0)
sec.page_height = Cm(29.7)
sec.top_margin = Cm(2.3)
sec.bottom_margin = Cm(2.2)
sec.left_margin = Cm(2.4)
sec.right_margin = Cm(2.4)
sec.different_first_page_header_footer = True

# ------------------------------------------------------------------ 基础样式
normal = doc.styles["Normal"]
normal.font.name = "Times New Roman"
normal.font.size = Pt(10.5)
normal.element.rPr.rFonts.set(qn("w:eastAsia"), BODY_CN)
normal.paragraph_format.line_spacing = 1.32
normal.paragraph_format.space_after = Pt(4)


def set_run_font(run, cn=BODY_CN, size=10.5, bold=False, color=None, name="Times New Roman"):
    run.font.name = name
    run._element.rPr.rFonts.set(qn("w:eastAsia"), cn)
    run.font.size = Pt(size)
    run.font.bold = bold
    if color is not None:
        run.font.color.rgb = color


def shade_paragraph(p, fill="F2F2F2"):
    pPr = p._p.get_or_add_pPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), fill)
    pPr.append(shd)


def shade_cell(cell, fill):
    tcPr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), fill)
    tcPr.append(shd)


def h(text, level=1):
    p = doc.add_heading(level=level)
    p.paragraph_format.space_before = Pt([14, 10, 8][level - 1])
    p.paragraph_format.space_after = Pt(6)
    p.paragraph_format.keep_with_next = True
    r = p.add_run(text)
    set_run_font(r, HEAD_CN, [16, 12.5, 11][level - 1], bold=True, color=RGBColor(0, 0, 0))
    return p


def para(text, bold=False, indent=True, size=10.5, space_after=4, color=None, align=None):
    p = doc.add_paragraph()
    p.paragraph_format.space_after = Pt(space_after)
    if indent:
        p.paragraph_format.first_line_indent = Pt(size * 2)
    if align is not None:
        p.alignment = align
    r = p.add_run(text)
    set_run_font(r, BODY_CN, size, bold=bold, color=color)
    return p


def bullet(text, size=10.5):
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Cm(0.75)
    p.paragraph_format.first_line_indent = Cm(-0.4)
    p.paragraph_format.space_after = Pt(2)
    r = p.add_run("· ")
    set_run_font(r, BODY_CN, size)
    r2 = p.add_run(text)
    set_run_font(r2, BODY_CN, size)
    return p


def code_block(lines):
    for line in lines:
        p = doc.add_paragraph()
        p.paragraph_format.left_indent = Cm(0.6)
        p.paragraph_format.space_after = Pt(0)
        p.paragraph_format.line_spacing = 1.0
        shade_paragraph(p, "F4F4F4")
        r = p.add_run(line if line else " ")
        set_run_font(r, BODY_CN, 8.5, name=MONO)


def caption(text):
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(2)
    p.paragraph_format.space_after = Pt(10)
    r = p.add_run(text)
    set_run_font(r, BODY_CN, 9, color=RGBColor(0x44, 0x44, 0x44))


def picture(name, width_cm=14.0, cap=None):
    path = os.path.join(SHOT, name)
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(6)
    p.paragraph_format.space_after = Pt(2)
    p.add_run().add_picture(path, width=Cm(width_cm))
    if cap:
        caption(cap)


def table(headers, rows, widths=None, font_size=9.5, header_fill="E8E8E8"):
    t = doc.add_table(rows=1, cols=len(headers))
    t.style = "Table Grid"
    t.alignment = WD_TABLE_ALIGNMENT.CENTER
    hdr = t.rows[0].cells
    for i, text in enumerate(headers):
        hdr[i].text = ""
        p = hdr[i].paragraphs[0]
        p.alignment = WD_ALIGN_PARAGRAPH.CENTER
        r = p.add_run(text)
        set_run_font(r, HEAD_CN, font_size, bold=True)
        shade_cell(hdr[i], header_fill)
    for row in rows:
        cells = t.add_row().cells
        for i, text in enumerate(row):
            cells[i].text = ""
            p = cells[i].paragraphs[0]
            p.paragraph_format.space_after = Pt(1)
            p.paragraph_format.line_spacing = 1.15
            r = p.add_run(text)
            set_run_font(r, BODY_CN, font_size)
    if widths:
        t.autofit = False
        tblPr = t._tbl.tblPr
        layout = OxmlElement("w:tblLayout")
        layout.set(qn("w:type"), "fixed")
        tblPr.append(layout)
        for i, w in enumerate(widths):
            t.columns[i].width = Cm(w)
        for row in t.rows:
            for i, w in enumerate(widths):
                row.cells[i].width = Cm(w)
    doc.add_paragraph().paragraph_format.space_after = Pt(2)
    return t


def page_break():
    doc.add_paragraph().add_run().add_break(WD_BREAK.PAGE)


# ------------------------------------------------------------------ 页眉页脚
header_p = sec.header.paragraphs[0]
header_p.alignment = WD_ALIGN_PARAGRAPH.CENTER
hr = header_p.add_run("计算机图形图像处理上机 · 第一人称低恐“后室”场景")
set_run_font(hr, BODY_CN, 8.5, color=RGBColor(0x88, 0x88, 0x88))

footer_p = sec.footer.paragraphs[0]
footer_p.alignment = WD_ALIGN_PARAGRAPH.CENTER
r = footer_p.add_run("— ")
set_run_font(r, BODY_CN, 9, color=RGBColor(0x66, 0x66, 0x66))
run = footer_p.add_run()
set_run_font(run, BODY_CN, 9, color=RGBColor(0x66, 0x66, 0x66))
fld1 = OxmlElement("w:fldChar"); fld1.set(qn("w:fldCharType"), "begin")
instr = OxmlElement("w:instrText"); instr.set(qn("xml:space"), "preserve"); instr.text = "PAGE"
fld2 = OxmlElement("w:fldChar"); fld2.set(qn("w:fldCharType"), "end")
run._r.append(fld1); run._r.append(instr); run._r.append(fld2)
r2 = footer_p.add_run(" —")
set_run_font(r2, BODY_CN, 9, color=RGBColor(0x66, 0x66, 0x66))

# ================================================================== 封面
for _ in range(3):
    doc.add_paragraph()

p = doc.add_paragraph()
p.alignment = WD_ALIGN_PARAGRAPH.CENTER
r = p.add_run("计算机图形图像处理")
set_run_font(r, HEAD_CN, 30, bold=True, color=RGBColor(0x1A, 0x1A, 0x1A))

p = doc.add_paragraph()
p.alignment = WD_ALIGN_PARAGRAPH.CENTER
r = p.add_run("上机作业报告")
set_run_font(r, HEAD_CN, 30, bold=True, color=RGBColor(0x1A, 0x1A, 0x1A))

doc.add_paragraph()

p = doc.add_paragraph()
p.alignment = WD_ALIGN_PARAGRAPH.CENTER
r = p.add_run("第一人称低恐“后室（Backrooms）”场景")
set_run_font(r, HEAD_CN, 16, bold=True, color=RGBColor(0x3C, 0x3C, 0x3C))

p = doc.add_paragraph()
p.alignment = WD_ALIGN_PARAGRAPH.CENTER
r = p.add_run("C++ · OpenGL 3.3 Core · GLFW · GLAD · GLM")
set_run_font(r, BODY_CN, 11, color=RGBColor(0x66, 0x66, 0x66))

for _ in range(3):
    doc.add_paragraph()

info = doc.add_table(rows=0, cols=2)
info.alignment = WD_TABLE_ALIGNMENT.CENTER
info.autofit = False
_layout = OxmlElement("w:tblLayout"); _layout.set(qn("w:type"), "fixed"); info._tbl.tblPr.append(_layout)
info.columns[0].width = Cm(3.8)
info.columns[1].width = Cm(10.2)
for k, v in [("课程名称", "计算机图形图像处理"),
             ("作业题目", "利用 vibe coding 制作第一视角的低恐后室场景"),
             ("姓    名", "张慧民"),
             ("学    号", "2024003516"),
             ("班级", "计科 12405"),
             ("完成日期", "2026 年 11 月 28 日")]:
    cells = info.add_row().cells
    cells[0].width = Cm(3.8)
    cells[1].width = Cm(10.2)
    p0 = cells[0].paragraphs[0]
    p0.alignment = WD_ALIGN_PARAGRAPH.RIGHT
    r0 = p0.add_run(k + "：")
    set_run_font(r0, BODY_CN, 11, bold=True)
    r1 = cells[1].paragraphs[0].add_run(v)
    set_run_font(r1, BODY_CN, 11)

page_break()

# ================================================================== 一
h("一、任务与成果概述", 1)

h("1.1 任务要求", 2)
para("按《计算机图形图像处理上机事项说明》，使用 C++ 调用 OpenGL（配合 GLAD、GLFW、GLM），"
     "利用 vibe coding 制作一个第一人称的低恐“后室（Backrooms）”场景。硬性约束包括：")
bullet("禁止引入游戏引擎（Unity/Unreal/Godot）、渲染框架、模型/场景加载库（如 assimp）；")
bullet("顶点与片元着色器必须是独立的 .vert / .frag 文件，运行时从磁盘读取并编译，禁止把 GLSL 内联在 .cpp 中；")
bullet("场景几何全部由代码生成的顶点数据构成，禁止任何外部图片、模型、贴图、音频文件；墙纸、地毯、天花板、灯管亮斑等纹理必须在运行时由算法生成；")
bullet("每次启动随机生成布局：必须有下坡或上坡、平地、不少于 6 条走廊、多个转角、至少 1 个分支，空间连通可走通，不能掉出地面、穿出天花板或走进几何体内部；")
bullet("第一人称相机、WASD 移动、碰撞或边界约束（不能穿墙、不能穿模）、场景中必须有雾；")
bullet("至少 2 个来源明确的点光源或面光源（与场景中的荧光灯位置对应）并按距离衰减；窗口或标题栏显示 FPS 与相机坐标（周期刷新）；窗口右上角显示俯视小地图；")
bullet("禁止突然全屏强闪、血腥或肢体、其他违禁事项和强恐；在此基础上增加些许低恐元素，并撰写项目说明文档（每项氛围设计写清设计意图，配不少于 6 张体现不同区域和光照条件的场景截图）。")

h("1.2 完成情况", 2)
para("本作业交付一个可直接用 Visual Studio 2022 打开、编译、运行的完整工程，全部约束均已满足，"
     "并额外实现了一套可复现的自动化自检与截图工具。主要成果如下：")

table(
    ["项目", "参数 / 结果"],
    [
        ["图形 API", "OpenGL 3.3 Core Profile（GLFW 3.5.1 + GLAD 3.3 core loader + GLM 0.9.8.5）"],
        ["渲染窗口", "1280 × 720，4 × MSAA，VSync 开启"],
        ["关卡规模", "19 × 19 网格，单格 2.2 m，关卡 41.8 m × 41.8 m，层高 2.8 m"],
        ["随机性", "种子来自 random_device + 高精度时钟，每次启动布局都不同"],
        ["实测统计", "走廊段 88、转角 28、分支路口 19、死胡同 9、坡道格子 53、最大落差 2.39 m、灯 40 盏"],
        ["几何规模", "墙面/地面/天花板合并为 3 个 VBO（约 2.3 万顶点），另有 40 块灯板与 24 个脚印贴花"],
        ["光源", "40 盏荧光灯（灯板位置即点光源位置），每帧取最近 16 盏送入着色器，1/(1+0.22d+0.22d²) 衰减"],
        ["着色器", "4 套程序 / 8 个独立的 .vert/.frag 文件，全部运行时读盘编译"],
        ["程序化纹理", "墙纸、地毯、天花板、灯罩 512²/256² RGBA8 + 128² 脚印 alpha 图，均由算法生成"],
        ["性能", "Debug 构建、关闭 VSync 时平均约 1600 FPS；开启 VSync 稳定 240 FPS（显示器刷新率）"],
        ["自检", "4 项全部 PASS（详见第九节）：连通性 100%、沿 BFS 路径行走 663.6 m 零越界、渲染达标、光源数量达标"],
    ],
    widths=[3.2, 12.6],
)

h("1.3 运行方式", 2)
para("用 Visual Studio 2022 打开 BackroomsLab.sln，平台选 x64、配置选 Debug（或 Release），按 Ctrl+F5 运行。"
     "程序启动后会自动随机生成一层关卡，鼠标控制视角，WASD 移动，Esc 退出。"
     "命令行还提供三种模式：")

table(
    ["命令行", "作用"],
    [
        ["BackroomsLab.exe", "正常游玩（交互模式）"],
        ["--shots", "自动巡场：固定种子生成关卡，依次走到 7 个机位并存图到 screenshots/"],
        ["--selftest", "自检：连通性、行走碰撞、渲染性能、光源数量"],
        ["--seed N", "指定随机种子，便于复现某一层布局"],
    ],
    widths=[4.6, 11.2],
)
para("按键：WASD 移动、鼠标转视角、Shift 加速、Esc 退出；F12 截图、F 减弱灯光闪烁、"
     "R 重新生成一层关卡、M 开关右上角小地图。")

page_break()

# ================================================================== 二
h("二、环境搭建", 1)

para("环境按课程提供的《环境搭建》文档逐步完成。为便于复现，下面按文档步骤记录实际执行情况，"
     "并给出本机使用的具体路径。依赖库统一放在 D:\\OpenGL，工程通过用户宏 $(OPENGL_ROOT) 引用，"
     "换机器时只需改这一个路径（或用环境变量 OPENGL_ROOT 覆盖）。")

h("2.1 逐步执行记录", 2)
table(
    ["文档步骤", "实际执行", "关键产物 / 路径"],
    [
        ["1. 下载 GLFW 源码包，解压并新建 build 目录",
         "解压 glfw-3.5.1 到 D:\\Downloads\\glfw-3.5.1，新建 build 目录",
         "D:\\Downloads\\glfw-3.5.1\\build"],
        ["2. 安装 CMake（Windows x64 installer）",
         "安装 CMake 4.5.1",
         "D:\\Cmake\\bin\\cmake.exe"],
        ["3. cmake-gui 填写源码目录与 build 目录",
         "Source = glfw-3.5.1，Build = build；同时用命令行补建 Release 配置",
         "CMakeCache.txt（generator：Visual Studio 17 2022）"],
        ["4. Configure 选择 IDE / 生成器",
         "选择 Visual Studio 17 2022 + x64，Finish",
         "x64 平台工程"],
        ["5-6. Generate → Open Project",
         "生成成功，打开 GLFW.sln",
         "build\\GLFW.sln"],
        ["7-8. 构建解决方案，进入 src/Debug 复制 glfw3.lib",
         "Debug / Release 各构建一次，复制两份库",
         "build\\src\\Debug\\glfw3.lib（1.54 MB）、build\\src\\Release\\glfw3.lib（0.73 MB）"],
        ["9. 创建 OpenGL 文件夹（libs / include）",
         "创建 D:\\OpenGL，下设 include 与 libs\\release",
         "D:\\OpenGL\\libs\\glfw3.lib、D:\\OpenGL\\libs\\release\\glfw3.lib"],
        ["10. GLAD 生成 loader，解压放 include",
         "使用课程提供的 glad.zip（GL 3.3 core，勾选 loader），复制 glad 与 KHR",
         "D:\\OpenGL\\include\\glad\\glad.h、KHR\\khrplatform.h"],
        ["11. VS 新建空项目，设置包含目录 / 库目录 / 附加依赖项",
         "建立 BackroomsLab 工程：$(OPENGL_ROOT)\\include、$(OPENGL_ROOT)\\libs、"
         "glfw3.lib;opengl32.lib;gdi32.lib;user32.lib;shell32.lib",
         "BackroomsLab.vcxproj"],
        ["12. glad.c 加入源文件，新建 main.cpp，运行出黑窗口",
         "glad.c 加入工程；main.cpp 首次构建即通过，能创建 1280×720 黑窗口",
         "src\\glad.c、src\\main.cpp"],
        ["13. 解压 GLM，包含目录加入 glm 路径，验证输出 2 1 0 1",
         "glm 复制到 D:\\OpenGL\\include\\glm，验证矩阵输出 2 1 0 1",
         "D:\\OpenGL\\include\\glm\\glm.hpp（0.9.8.5）"],
        ["14. 项目 → 导出模板",
         "把工程导出为模板（可选步骤），便于新建同类 OpenGL 工程",
         "BackroomsLab 工程模板"],
    ],
    widths=[5.4, 6.6, 6.6],
    font_size=8.5,
)

h("2.2 工程属性配置（第 11 步的等价配置）", 2)
table(
    ["属性项", "值"],
    [
        ["C/C++ → 常规 → 附加包含目录", "$(ProjectDir)src;$(OPENGL_ROOT)\\include"],
        ["链接器 → 常规 → 附加库目录", "Debug：$(OPENGL_ROOT)\\libs；Release：$(OPENGL_ROOT)\\libs\\release;$(OPENGL_ROOT)\\libs"],
        ["链接器 → 输入 → 附加依赖项", "glfw3.lib;opengl32.lib;gdi32.lib;user32.lib;shell32.lib"],
        ["C/C++ → 语言 → C++ 语言标准", "ISO C++17（stdcpp17）"],
        ["C/C++ → 命令行 → 附加选项", "/utf-8（保证中文注释与输出不乱码）"],
        ["C/C++ → 代码生成 → 运行库", "Debug：多线程调试 DLL (/MDd)；Release：多线程 DLL (/MD)"],
        ["链接器 → 系统 → 子系统", "控制台（便于打印关卡信息与自检结果）"],
        ["调试 → 工作目录", "$(ProjectDir)（保证运行时可读到 shaders 目录）"],
    ],
    widths=[6.2, 9.6],
    font_size=9,
)

h("2.3 遇到的问题与处理", 2)
bullet("Debug / Release 运行库不匹配：GLFW 静态库在 Debug 下用 /MDd、Release 下用 /MD 编译，"
       "若把 Debug 版的 glfw3.lib 链接到 Release 工程会报 LNK2038（RuntimeLibrary mismatch）。"
       "解决：分别构建两种配置的 glfw3.lib，工程按配置指向不同库目录。")
bullet("CMake 4.x 对老工程的兼容性：新版 CMake 移除了对 cmake_minimum_required < 3.5 工程的兼容，"
       "若使用旧版 GLFW 源码需要加 -DCMAKE_POLICY_VERSION_MINIMUM=3.5；本次使用的 glfw 3.5.1 声明 3.16，无此问题。")
bullet("中文乱码：源文件使用 UTF-8 保存，工程添加 /utf-8，并在 main() 中调用 SetConsoleOutputCP(65001)，"
       "控制台中文输出正常。")
bullet("高 DPI 缩放：窗口逻辑尺寸与 glReadPixels 的实际像素不同（本机 150% 缩放），"
       "截图统一以 glfwGetFramebufferSize 的像素尺寸为准。")
bullet("着色器路径：程序按 shaders/、../shaders/、exe 目录下的 shaders 等候选路径依次查找，"
       "无论从 VS 里启动还是直接双击 exe 都能读到 shader 文件。")

h("2.4 依赖的两种来源（仓库自带，无需重复搭建）", 2)
para("为了方便老师/同学直接编译，仓库的 third_party\\OpenGL 目录里附带了一份与本机完全相同的依赖："
     "GLFW 3.5.1 头文件与 Debug/Release 两个 glfw3.lib、GLAD 3.3 core loader、GLM 0.9.8.5 头文件。"
     "工程通过 OPENGL_ROOT 用户宏按下面的顺序查找依赖：")
bullet("若设置了环境变量 OPENGL_ROOT，优先使用它；")
bullet("若 D:\\OpenGL\\include\\glad\\glad.h 存在（也就是按《环境搭建》文档搭好的本机路径），使用 D:\\OpenGL；")
bullet("否则使用工程目录下的 third_party\\OpenGL。")
para("因此本机仍然走的是按文档搭建的 D:\\OpenGL（第二节的步骤全部真实执行过）；"
     "而把仓库克隆到别的机器上时，不需要任何配置就能直接打开工程编译。"
     "我已用“强制指向 third_party\\OpenGL”的方式重新构建了 Debug 与 Release 并跑通全部自检，验证这条回退路径可用。")

page_break()

# ================================================================== 三
h("三、程序结构与渲染流程", 1)

h("3.1 文件分工", 2)
table(
    ["文件", "职责"],
    [
        ["src/main.cpp", "窗口与 GL 上下文、输入、第一人称相机与碰撞移动、渲染主循环、"
                         "点光源筛选与 uniform 上传、右上角小地图、标题栏 FPS/坐标、BMP 截图、"
                         "巡场模式与自检模式"],
        ["src/Level.h / .cpp", "随机迷宫生成（DFS 回溯 + 环路 + 长走廊）、BFS 高度场与坡道、"
                               "顶点高度插值、可见面几何合并（墙/地/顶）、荧光灯与灯板布置、"
                               "脚印贴花布置、碰撞与地面高度查询、关卡统计"],
        ["src/Procedural.h / .cpp", "可平铺 value noise / fBm；墙纸、地毯、天花板、灯罩、脚印 5 张纹理的"
                                    "逐像素生成与 GL 上传"],
        ["src/Shader.h", "着色器编译与 uniform 设置封装（课程提供，未修改）"],
        ["src/Camera.h", "第一人称相机：由 Yaw/Pitch 生成 Front/Right/Up 与 view 矩阵（课程提供，未修改）"],
        ["shaders/scene.vert / .frag", "场景主着色器：多点点光源 + 预烘焙 AO + 程序化污渍 + 指数雾 + 色调映射 + 抖动"],
        ["shaders/decal.vert / .frag", "地面贴花（脚印），带 alpha 混合与雾"],
        ["shaders/overlay.vert / .frag", "2D 叠加层，直接以 NDC 坐标绘制小地图"],
        ["shaders/post.vert / .frag", "全屏三角形后期：暗角、胶片颗粒、画面呼吸"],
    ],
    widths=[4.8, 11.0],
    font_size=9,
)

h("3.2 每帧渲染流程", 2)
para("主循环（固定顺序，便于控制状态）：", indent=True)
code_block([
    "读取 dt → 处理 WASD 输入（轴分离碰撞移动）→ 相机高度贴合地面 + 头部起伏",
    "→ 更新每盏灯的闪烁状态（CPU）→ 按距离排序取最近 16 盏灯",
    "→ glClear（颜色 = 用同一色调映射公式换算过的雾色）",
    "→ 场景 Pass：墙 / 地面 / 天花板（3 次 draw call）",
    "→ 再逐盏绘制 40 块自发光灯板（各自模型矩阵与亮度）",
    "→ 贴花 Pass：脚印（alpha 混合，关闭深度写入）",
    "→ 后期 Pass：全屏三角形绘制暗角与颗粒（黑色 alpha 叠加，只压暗不闪）",
    "→ 小地图 Pass：动态 VBO 绘制俯视图（背景、格子、灯、玩家箭头与视野扇形）",
    "→ glfwSwapBuffers → 每 0.25 s 刷新标题栏 FPS 与相机坐标",
])

para("场景几何不是“每个方块一次 draw call”，而是把整个关卡的墙面、地面、天花板分别合并成三个大 VBO："
     "墙面只生成与走廊相邻的可见面（每个面从顶点高度延伸到天花板高度，正好贴合坡道），"
     "地面与天花板逐格生成四边形并使用共享的顶点高度，因此坡道处没有任何台阶或裂缝。"
     "整层关卡只需 3 + 40 + 1 次绘制调用。")

page_break()

# ================================================================== 四
h("四、随机关卡生成", 1)

h("4.1 迷宫：DFS 回溯 + 环路 + 长直走廊", 2)
para("关卡使用“奇偶网格”表示：19 × 19 个格子，奇坐标格是房间/路口，偶坐标格是墙或通道。"
     "生成时先把所有节点格挖空，再用深度优先回溯（递归回溯法）随机打通相邻节点之间的墙，"
     "得到一棵覆盖全部 9 × 9 = 81 个节点的生成树——这就天然保证了“空间完全连通、可走通”，"
     "同时必然产生大量走廊、转角、分支与死胡同。")
para("为了不让迷宫过于“绕”，在生成树的骨架上再做两件事：")
bullet("随机再打通 3 ~ 5 处墙，制造环路，让空间不是纯粹的树；")
bullet("横向或纵向打通 4 条长直走廊（跨越 5 个以上节点），形成“一眼望不到头”的长走廊，"
       "这是后室最典型的空间感受，也让雾与灯光衰减能被明显观察到。")

h("4.2 高程：BFS 距离场 → 连续坡道", 2)
para("高度场不是随手随机，而是以出生点为根做 BFS，得到每个节点的“走廊距离” d，再令")
code_block(["h(d) = -drop * smoothstep((d - d0) / (d1 - d0))",
            "d0 = 3~4，d1 = d0 + 6~8，drop = 2.1~2.95 m"])
para("即出生点附近是平地，向外走一段是平滑下坡（坡度约 1:7，可以正常行走），"
     "最深处是一片整体下沉约 2.4 m 的平地。由于 smoothstep 的斜率有界，"
     "相邻节点的高差总小于 0.55 m，不会出现“台阶”。")
para("为了让渲染出来的地面真正连续，再做两层插值：通道格的高度取两端节点的平均；"
     "网格顶点的高度取周围开放格的平均。于是每个格子的地面四边形由 4 个共享顶点高度决定，"
     "整片地面和天花板是连续曲面；相机高度则对所在格的 4 个顶点做双线性插值，"
     "所以上下坡时视点平滑升降，不会抖动或“掉出地面”。")

h("4.3 实测统计（种子 20261128）", 2)
table(
    ["指标", "数值", "说明"],
    [
        ["走廊段数（节点间通道）", "88", "要求 ≥ 6"],
        ["转角处", "28", "度为 2 且两条通道互相垂直的节点"],
        ["分支路口", "19", "度 ≥ 3 的节点，要求 ≥ 1"],
        ["死胡同", "9", "度为 1 的节点"],
        ["坡道格子", "53", "高度介于坡顶与谷底之间的开放格"],
        ["最大落差", "2.39 m", "下沉区域与出生点平面的高差"],
        ["开放格子总数", "169", "连通性自检 169/169 可达"],
        ["荧光灯", "40 盏", "其中 34 盏点亮，含 1 盏应急红灯"],
    ],
    widths=[5.0, 3.0, 8.0],
    font_size=9,
)
para("这些数字随种子变化，但量级稳定：每层都远大于“6 条走廊 / 多个转角 / 1 个分支”的要求。"
     "程序启动时会把当前层的种子与统计打印到控制台，便于核对。")

page_break()

# ================================================================== 五
h("五、材质、光照与后期", 1)

h("5.1 程序化纹理（全部运行时生成，无外部图片）", 2)
para("纹理生成使用“可平铺的 value noise + 分形叠加（fBm）”：噪声格点索引按纹理周期取模，"
     "因此贴图左右/上下无缝拼接；再用哈希随机数制造块状色差、脏痕、霉斑、水渍等低频与高频细节。"
     "5 张纹理都是逐像素算出 RGBA 后 glTexImage2D 上传，并生成 mipmap 与 8× 各向异性过滤。")

table(
    ["纹理", "尺寸", "算法要点"],
    [
        ["墙纸", "512²", "米黄色底色；16 条一循环的细竖条纹（余弦取幂）；低频色差 + 高频纸面颗粒；"
                         "竖向流痕（低频 fBm 阈值化后压暗）；霉斑（另一组 fBm 混入墨绿）；"
                         "靠近地面 28% 的高度额外压暗做踢脚污垢"],
        ["地毯", "512²", "土黄底色；220 格点的高频绒毛噪声 + 22 格点中频起伏 + 斜向织纹；"
                         "低频脏污斑块在阈值化后混入深褐色"],
        ["天花板", "512²", "矿棉板：每张贴图 2×2 块，块缝压暗、每块随机亮度略有差异；"
                           "板面孔洞颗粒；水渍（低频 fBm）混入黄褐色"],
        ["灯罩", "256²", "亮白底色 + 三根灯管的正弦明暗 + 中心更亮 + 边缘金属框 + 少量灰尘斑点"],
        ["脚印", "128²", "按鞋底“半宽随纵向变化”的轮廓函数生成 alpha：前掌宽、足弓收窄、后跟圆润，"
                         "足弓处略淡，边缘软化，再用哈希噪声做湿痕"],
    ],
    widths=[2.2, 1.8, 11.8],
    font_size=8.5,
)

para("除贴图本身，片元着色器还会再叠一层程序化污渍：墙面用“竖向流痕”形式的 fBm（与墙面平行、沿高度变化），"
     "地面/天花板用平面斑块；再加上逐像素的细颗粒噪声，让同一张贴图在不同位置看起来不一样，"
     "避免大面积重复感。")

h("5.2 光照", 2)
para("场景共有 40 盏荧光灯，每盏灯对应一块贴在天花板上的灯板（位置、朝向由所在格子决定），"
     "灯板下方 0.22 m 处就是它的点光源位置。由于 40 盏灯远多于着色器能承受的数量，"
     "每帧按与相机的距离排序，只把最近的 16 盏送入着色器（uLightPos / uLightColor 数组）。"
     "着色器对每盏灯计算：")
code_block([
    "atten = 1 / (1 + 0.22 d + 0.22 d²)        // 距离衰减",
    "diffuse = max(dot(N, L), 0) * 0.82 + 0.18 * (dot(N,L)*0.5+0.5)   // 半兰伯特过渡",
    "spec   = pow(max(dot(N, H), 0), 24) * 0.12                        // 地面的潮湿高光",
    "color  = albedo * (ambient + Σ lightColor_i * atten_i * wrap_i) * AO + spec * AO",
])
para("灯板本身用自发光通道绘制（uEmissiveColor = 灯色 × 当前亮度），坏灯时灯板自然变黑。"
     "另外每个顶点都预烘焙了 AO（顶点周围 4 个格子中实心格数量越多越暗），"
     "在墙脚、墙角形成自然的接触阴影，弥补没有实时阴影的不足。")

h("5.3 雾、曝光与后期", 2)
code_block([
    "fog   = 1 - exp(-(density * dist)²)      // 指数雾，density = 0.072",
    "color = mix(color, fogColor, fog)",
    "color = color * exposure;  color = color / (color + 1);  color = pow(color, 1/2.2)",
])
para("雾用的是指数雾（exp 雾），雾色与清屏色使用同一套色调映射公式换算，所以远景与地平线完全无缝。"
     "色调映射采用 Reinhard + gamma 2.2，灯板等自发光体不会过曝成纯白；"
     "最后在片元里加 ±0.5/255 的抖动，消除暗部渐变的 8 bit 色带。")
para("后期 Pass 再叠一层全屏效果：四角暗角、只压暗不增亮的胶片颗粒、以及极缓慢的“呼吸”亮度变化。"
     "全部用黑色 + alpha 的叠加实现，绝不会出现突然全屏强闪。")

page_break()

# ================================================================== 六
h("六、交互、碰撞与高度跟随", 1)

para("相机使用课程提供的 Camera 类（Yaw/Pitch 生成 Front/Right/Up 与 view 矩阵），"
     "鼠标水平移动改变 Yaw、垂直移动改变 Pitch（限制 ±89°），按 Esc 或点击关闭按钮退出。"
     "移动不直接改 Position，而是交给带碰撞的移动函数：")
code_block([
    "// 轴分离碰撞：先试 X 再试 Z，任一方向被挡就只在另一方向滑动（贴墙滑行）",
    "if (canStand(pos.x + dx, pos.z, r)) pos.x += dx;",
    "if (canStand(pos.x, pos.z + dz, r)) pos.z += dz;",
    "// canStand：以玩家半径 r = 0.28 m 的方框检查 4 个角点所在格子是否实心",
    "// 高度贴合：y = floorHeightAt(x, z)（4 个顶点高度双线性插值）+ 1.55 m + 头部起伏",
])
para("由于墙体的碰撞边界就是网格线本身（渲染出来的墙面正好落在格边界上），"
     "这种“方框 vs 格子”的判定与实际几何完全一致，不会出现视觉上还没贴到墙就被挡住、"
     "或者穿进墙里的情况。相机高度被钳制在“地面 + 0.35 m”与“地面 + 层高 - 0.12 m”之间，"
     "既不会掉出地面，也不会穿出天花板；万一因为浮点误差进入实心格，会兜底传送回出生点。")
para("行走时还有两个细节：头部随步伐做 ±3.2 cm 的正弦起伏（停下时平滑收敛），"
     "以及视角高度随坡道连续变化，让下坡时产生真实的“走下去”的感觉。")

page_break()

# ================================================================== 七
h("七、低恐氛围设计（设计意图与实现）", 1)

para("题目要求“基于以上约束，增加些许低恐元素，具体内容自行斟酌”。本作刻意避开了跳脸、强闪、"
     "血腥与怪物：低恐的效果来自“熟悉的日常空间被一点点侵蚀”的不协调感，"
     "而不是突然的惊吓。下面逐项说明每一项氛围设计的设计意图、实现方式与对应截图。")

h("7.1 发黄的旧墙纸与霉斑 —— 让“日常”变得可疑", 2)
para("设计意图：后室的恐怖首先来自“这里本该是一个正常的办公空间”。米黄色竖条纹墙纸是最典型的"
     "旧办公楼材质，一眼看去平常；但霉斑、竖向流痕与墙脚的污垢让“日常”慢慢变脏，"
     "观众会先感到“不对劲”，再意识到“这里已经很久没人维护了”。"
     "实现：墙纸纹理用条纹 + 两组不同频率的 fBm 分别生成霉斑与流痕，靠近地面的一圈额外压暗；"
     "着色器再叠一层随位置变化的污渍，避免贴图重复。")
picture("01_起始走廊.png", 14.6,
        "图 1  起始走廊：随机生成的出生点，正对一条长走廊，黄色竖条纹墙纸与矿棉板天花板")

h("7.2 荧光灯老化与局部坏灯 —— 光源不可靠", 2)
para("设计意图：后室最经典的意象就是“嗡嗡作响、随时会灭的荧光灯”。灯不是背景，而是叙事者："
     "它会闪、会坏、会在你走到一半时突然暗下去。闪烁被刻意做成缓慢的、局部单灯的明暗起伏"
     "（每个闪烁态持续约 0.25 s 并带平滑过渡），既保留了灯管接触不良的质感，又坚决避免了"
     "“突然全屏强闪”。按 F 键可以把闪烁减弱为稳定微亮，照顾对频闪敏感的观众。"
     "实现：每盏灯有独立相位与状态机（稳定/闪烁/坏灯/应急红），CPU 每帧更新亮度并重新排序送入着色器，"
     "灯板的自发光强度与点光源亮度同步，所以“灯灭”时灯板也真的黑了。")
picture("02_荧光灯下.png", 14.6,
        "图 2  荧光灯下：走廊中段的两盏灯，灯板自发光与地面的光斑、墙面的亮暗过渡")

h("7.3 下沉的坡道与错层 —— 空间失控", 2)
para("设计意图：水平迷宫的“迷路”是安全的，垂直方向的“变化”才让人不安——你以为走廊是平的，"
     "脚下却慢慢向下沉。高度场由 BFS 距离决定，因此越往深处走地势越低，最深处整体下沉 2.4 m，"
     "而灯光依旧均匀地铺在墙面上，这种“一切都正常，只有地板不对”的错位感是低恐的核心。"
     "实现：smoothstep 生成连续坡道，墙、地、天花共用顶点高度，坡道上没有任何台阶或裂缝。")
picture("03_下坡.png", 14.6,
        "图 3  下坡：走廊地面缓缓下沉，两侧墙面与天花板随高度一起倾斜")

h("7.4 岔路口与长走廊 —— 重复与失去方向感", 2)
para("设计意图：后室的恐怖有一半来自“无限重复”。每层都是随机生成的同一种走廊，转角、岔路、"
     "死胡同的排列每次都不同，却都长得一样；右上角的小地图既是功能性的导航，也在不断提醒你"
     "“这一层很大、你只走了很小一部分”。")
picture("04_岔路口.png", 14.6,
        "图 4  岔路口：三条走廊交汇，左右各有一条分支；右上角小地图同步显示岔路与坡道颜色")

h("7.5 应急红灯 —— 一个不该出现的颜色", 2)
para("设计意图：整层只有黄、灰、褐几种“正常”的颜色，唯独最深处的死胡同里亮着一盏暗红色的应急灯。"
     "没有任何解释它的文字或道具，只靠颜色差告诉玩家“这里发生过什么”。它是本作唯一一处“非日常”的光源，"
     "也是引导玩家往深处走的线索。实现：红灯是灯的一种特殊类型（type = 3），"
     "颜色 (1.0, 0.075, 0.045)、亮度缓慢呼吸，灯板同步变红，小地图上以红点标出。")
picture("05_应急红灯.png", 14.6,
        "图 5  应急红灯：死胡同尽头的红色应急灯把墙面与天花板染成红色")

h("7.6 湿地上的脚印 —— 有人先来过", 2)
para("设计意图：这是全场景唯一的“痕迹类”恐怖元素。地毯上有一串从走廊深处延伸过来的湿脚印，"
     "走向拐角之后消失——没有脚印的主人，没有声音，也没有脚印走回来的痕迹。"
     "它比任何怪物都更让人不安，因为它暗示“这里刚刚还有别人”，同时完全避开了血腥、肢体与跳脸。"
     "实现：一次生成 24 个脚印贴花（128² alpha 纹理，按鞋底轮廓算法生成），"
     "沿一条随机走廊按 0.78 m 的步幅左右交错排布，贴地 8 mm 并做 alpha 混合与雾衰减。")
picture("06_湿脚印.png", 14.6,
        "图 6  湿脚印：地摊式贴花沿走廊延伸，走向转角后消失")

h("7.7 雾、暗角与颗粒 —— 视线被一点点吃掉", 2)
para("设计意图：后室永远看不到尽头。指数雾让 20 m 之外的走廊彻底融进黑暗，"
     "四角暗角把注意力压缩到画面中央，轻微颗粒则让画面像一段低照度的监控录像。"
     "再加上极缓慢的“呼吸”亮度变化，长时间观看会产生轻微的不适感——这正是低恐想要的效果。"
     "实现：指数雾 density 0.072；后期 Pass 用黑色 + alpha 叠加实现暗角（0.55 上限）、"
     "颗粒（±7% 只压暗）与 0.02 幅度的呼吸，所有效果都做了幅度限制，不会突然强闪。")
picture("07_长走廊.png", 14.6,
        "图 7  长走廊：两盏灯沿走廊向远处排开，尽头完全没入黑暗，正是“看不到头”的效果")

h("7.8 天花水渍、墙脚污垢与镜头起伏 —— 时间感与生理感", 2)
para("设计意图：水渍、掉渣、踢脚线附近的污垢这些“时间痕迹”不需要剧情，它们本身就在说"
     "“这里已经很久了”。镜头在行走时的轻微上下起伏则把“人”放回场景里："
     "你会下意识地跟着画面的节奏呼吸，安静得只剩自己的脚步。"
     "实现：天花板纹理中的水渍用的是低频 fBm 阈值化；墙脚污垢在墙纸纹理里按高度压暗；"
     "镜头起伏为 ±3.2 cm 的正弦，停下时指数收敛，不会晃动到晕。")

h("7.9 明确回避的内容（与 3.4 条一致）", 2)
bullet("不做任何突然的全屏强闪：灯光闪烁只作用于单个灯，且用 0.1 s 级的时间常数平滑过渡；")
bullet("没有血腥、肢体、尸体、怪物模型与跳脸；")
bullet("没有声音，因此不存在突发音效惊吓；")
bullet("闪烁可按 F 键减弱，长时间观看更友好。")

page_break()

# ================================================================== 八
h("八、约束符合性自查", 1)

para("对照《上机事项说明》的每一条硬性约束逐项自查如下。")

table(
    ["条款", "要求", "本作实现", "证据"],
    [
        ["3.1-1", "C++ OpenGL；禁止游戏引擎、渲染框架、模型/场景加载库（如 assimp）",
         "仅使用 OpenGL 3.3 Core + GLFW + GLAD + GLM，未引入任何其他第三方库",
         "工程“附加依赖项”只有 glfw3.lib 与系统库"],
        ["3.1-2", "顶点/片元着色器必须是独立 .vert/.frag 文件，运行时读盘编译；禁止内联 GLSL",
         "shaders/ 下 4 套共 8 个文件；Shader.h 用 std::ifstream 读入并编译；"
         "全工程没有一处 const char* 形式的 GLSL 字符串",
         "shaders/*.vert、*.frag；src/Shader.h"],
        ["3.1-3", "几何全部由代码生成；禁止外部图片/模型/贴图/音频；"
                  "墙纸/地毯/天花板/灯管亮斑纹理必须运行时算法生成",
         "所有顶点由 Level.cpp 按格子程序化生成；5 张纹理由 Procedural.cpp 用哈希随机 + 可平铺 fBm 逐像素生成；"
         "工程内没有任何图片/模型/音频资源文件",
         "src/Level.cpp、src/Procedural.cpp；仓库内无 .png/.jpg/.obj/.wav 资源"],
        ["3.2-1", "每次启动随机布局；须有下坡或上坡、平地、≥6 条走廊、多个转角、≥1 个分支；"
                  "空间连通可走通；不得掉出地面、穿出天花板、走进几何体内部",
         "种子取自 random_device + 高精度时钟；DFS 迷宫保证连通；BFS 高度场生成连续下坡与两块平地；"
         "轴分离碰撞 + 双线性高度贴合 + 越界兜底",
         "实测 88 走廊段 / 28 转角 / 19 分支 / 53 坡道格 / 落差 2.39 m；"
         "自检 1 连通 169/169；自检 2 行走 663.6 m 违规 0 次"],
        ["3.2-2", "第一人称相机，WASD 移动", "Camera 类 + 鼠标视角；WASD 移动，Shift 加速", "main.cpp 输入与相机部分"],
        ["3.2-3", "须有碰撞或边界约束，不能穿墙、不能穿模", "玩家半径 0.28 m 的方框与格子碰撞，轴分离滑动", "自检 2 零违规；Level::canStand()"],
        ["3.2-4", "场景中得有雾（线性雾或指数雾）", "指数雾，density 0.072，雾色与清屏色同公式换算", "scene.frag、main.cpp"],
        ["3.3-1", "至少 2 个来源明确的点光源或面光源（与荧光灯位置对应），按距离衰减",
         "40 盏荧光灯，灯板位置即光源位置；每帧取最近 16 盏；1/(1+0.22d+0.22d²) 衰减",
         "自检 4：点亮光源 34 盏 ≥ 2"],
        ["3.3-2", "窗口或标题栏显示 FPS 与相机坐标 (x,y,z)，周期刷新", "标题栏每 0.25 s 刷新一次",
         "图 8 窗口截图（标题栏显示 FPS 与坐标）"],
        ["3.3-3", "窗口右上角显示俯视小地图", "小地图绘制墙体/走廊（按高度着色）/灯/玩家朝向与视野扇形",
         "图 1~8 右上角"],
        ["3.4-1", "禁止突然全屏强闪、血腥或肢体、其他违禁事项和强恐",
         "闪烁仅单灯局部且平滑；无血腥、无肢体、无怪物、无跳脸、无音效；闪烁可 F 键减弱", "第七节 7.9"],
        ["四", "在基本约束外增加低恐元素，每项写清设计意图并配 ≥6 张不同区域与光照的截图",
         "7 项氛围设计，逐项给出意图、实现与截图", "第七节；图 1~7（另加图 8 窗口截图）"],
        ["五", "撰写项目说明文档，包含 ≥6 张场景截图；源码 + 文档上传公开代码仓库",
         "本文档 + 8 张截图；仓库地址见第十节", "本文件"],
    ],
    widths=[1.4, 4.4, 6.2, 3.8],
    font_size=8,
)

page_break()

# ================================================================== 九
h("九、运行结果与自检", 1)

h("9.1 程序启动信息", 2)
para("启动时程序会打印 OpenGL/显卡信息与当前关卡的随机统计，便于核对“每次启动都不同”且各项指标达标：")
code_block([
    "[OpenGL] 3.3.0 NVIDIA 560.94",
    "[显卡]   NVIDIA GeForce RTX 4060 Laptop GPU/PCIe/SSE2",
    "--------------------------------------------------------------------",
    "[关卡] 随机种子 seed = 20261128",
    "[关卡] 网格 19 x 19  (单格 2.2 米, 关卡 41.8 x 41.8 米)",
    "[关卡] 走廊段数 = 88 | 转角 = 28 | 分支路口 = 19 | 死胡同 = 9",
    "[关卡] 坡道格子 = 53 | 最大落差 = 2.38627 米 | 灯 = 40 盏",
    "--------------------------------------------------------------------",
])

h("9.2 自检结果（--selftest）", 2)
para("为了把“连通、可走通、不穿墙、不掉出地面、不穿顶、至少有 2 个光源、性能达标”这些定性要求变成可复核的证据，"
     "程序内置了自检模式：先做一次格子级洪泛检查连通性，再沿 20 条 BFS 路径真实“走”663 米，"
     "每一帧都检查是否进入实心格、相机与地面的距离是否合法，最后测渲染性能与光源数量。")
code_block([
    "[自检] 重新生成关卡 seed = 20261128",
    "[自检 1] 连通性：可达 169 / 169 个走廊格子 -> PASS",
    "[自检 2] 沿 20 条 BFS 路径行走 663.577 米，经过 101 / 169 个格子，卡住 0 帧，",
    "         越界/穿墙违规 0 次 -> PASS",
    "[自检 3] 渲染 240 帧耗时 0.143 秒 -> 平均 1678.6 FPS -> PASS",
    "[自检 4] 点光源数量 34（要求 >= 2）-> PASS",
    "",
    "[自检] 总计 全部通过",
])
para("Debug 与 Release 两种配置均通过全部自检；开启 VSync 时稳定在显示器刷新率（本机 240 FPS），"
     "画面无卡顿。")

h("9.3 标题栏与窗口", 2)
para("窗口标题栏实时显示 FPS 与相机坐标（每 0.25 s 刷新），窗口右上角是俯视小地图；"
     "下图是运行中直接截取的窗口（含标题栏）。")
picture("08_窗口与标题栏.png", 13.0,
        "图 8  运行窗口：标题栏显示 “FPS 241 | Camera (x=-8.80, y=1.55, z=-4.40)”，右上角为小地图")

# ================================================================== 十
h("十、提交清单与代码仓库", 1)

h("10.1 提交内容", 2)
table(
    ["内容", "位置", "说明"],
    [
        ["源代码工程", "BackroomsLab.sln / BackroomsLab.vcxproj / src / shaders", "VS2022 打开即可编译运行"],
        ["项目说明文档", "docs/项目说明.docx", "本文件"],
        ["场景截图", "docs/screenshots/", "7 张场景图 + 1 张窗口标题栏图（共 8 张）"],
        ["运行说明", "README.md", "环境搭建、编译、操作、约束自查"],
        ["第三方依赖", "third_party/OpenGL/", "GLFW 头文件 + glfw3.lib（Debug/Release）+ GLAD + GLM，克隆后免配置即可编译"],
        ["自检与截图工具", "src/main.cpp 中的 --selftest / --shots", "可复现的自检与巡场截图"],
    ],
    widths=[3.4, 6.4, 6.0],
    font_size=9,
)

h("10.2 代码仓库", 2)
para("源码与文档已整理为一个独立的 Git 仓库（含 README、.gitignore），推送到公开仓库后填在下表：")
table(
    ["项目", "内容"],
    [
        ["仓库平台", "GitHub（公开仓库，账号 Sylus-girl）"],
        ["仓库地址", "https://github.com/Sylus-girl/BackroomsLab"],
        ["仓库内容", "BackroomsLab.sln、src/、shaders/、docs/（含本文档与截图）、README.md"],
    ],
    widths=[3.0, 12.8],
    font_size=9,
)
para("注：仓库 third_party/OpenGL 中已附带 GLFW 头文件、Debug/Release 版 glfw3.lib、GLAD 与 GLM，"
     "克隆后无需重新编译第三方库即可直接打开工程；若想按《环境搭建》文档自建 D:\\OpenGL，"
     "设置环境变量 OPENGL_ROOT 指向新路径即可覆盖（详见 README 第 1 节与 third_party/OpenGL/README.md）。")

h("10.3 复现步骤", 2)
bullet("克隆仓库到本地（路径不要含空格与中文）；")
bullet("可选：按 README 第 5 节自己编译 GLFW、放置 GLAD/GLM 得到 D:\\OpenGL（仓库已自带 third_party\\OpenGL，可跳过这一步）；")
bullet("用 VS2022 打开 BackroomsLab.sln，x64 + Debug，Ctrl+F5 运行；")
bullet("可选：BackroomsLab.exe --selftest 复查自检；BackroomsLab.exe --shots 重新生成截图。")

doc.add_paragraph()
p = doc.add_paragraph()
p.alignment = WD_ALIGN_PARAGRAPH.CENTER
r = p.add_run("— 报告完 —")
set_run_font(r, BODY_CN, 10, color=RGBColor(0x88, 0x88, 0x88))

doc.save(OUT)
print("saved:", OUT)
