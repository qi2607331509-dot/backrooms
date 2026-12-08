# Backrooms · 第一视角低恐后室（C++ / OpenGL 3.3）

计算机图形图像处理课程上机作业（袁思琪 · 2024003361 · 计科12404）。用 C++ + OpenGL（GLAD + GLFW + GLM）纯手写管线，
在运行时用代码生成一个**每次启动都不一样**的后室迷宫：坡道、走廊、转角、岔路、
荧光灯、地毯与墙纸全部由程序化函数与顶点数据构成，不加载任何外部模型、贴图、音频。

![出生大厅](docs/images/01_lobby.jpg)

## 快速开始

```bat
:: 1. 编译（需要 VS2022 的 MSVC，脚本里已有 vcvars64.bat 的默认路径）
build.bat

:: 2. 运行（在仓库根目录，shaders 目录必须能被找到）
build\backrooms.exe
```

或者用 CMake：

```bat
cmake -S . -B build_cmake -G "Visual Studio 17 2022" -A x64
cmake --build build_cmake --config Release
```

## 操作

| 按键 | 作用 |
| --- | --- |
| W / A / S / D | 前后左右移动（有碰撞，不穿墙、不穿模） |
| 鼠标 | 转头（进入后自动锁定鼠标） |
| Shift | 快走 |
| F12 | 保存当前画面为 `shot_XX.bmp` |
| M | 释放 / 重新锁定鼠标 |
| ESC | 退出 |

窗口标题栏实时显示 **FPS** 与 **相机坐标 (x, y, z)**；窗口右上角是**俯视小地图**
（黄=常规区，红=维护区，蓝=失明区，绿点=安全出口，红点=人影，白色三角=玩家朝向）。

## 命令行

```text
backrooms.exe [--seed N] [--shader DIR] [--width W] [--height H] [--capture DIR]
```

* `--seed N`：固定随机种子（布局可复现），不给则每次启动随机。
* `--capture DIR`：自动巡览模式，按关卡里的 10 个特征机位逐点渲染并保存 BMP，
  用于生成说明文档里的截图。
* `--shader DIR`：着色器目录，默认 `shaders`。

## 目录

```text
src/             C++ 源码（Level 生成 / Renderer / Minimap / Capture / main）
shaders/         独立的 .vert / .frag 文件，运行时从磁盘读取并编译
third_party/     glad、glfw-3.4、glm-0.9.8.5（随仓库提供，无需联网）
docs/            项目说明文档与截图
build.bat        MSVC 一键编译脚本
CMakeLists.txt   CMake 工程
```

## 文档

详细说明（场景构成、逐项氛围设计意图、11 张截图）见
[docs/项目说明.md](docs/项目说明.md)。

## 约束自检

| 硬性约束 | 实现 |
| --- | --- |
| C++ + OpenGL，不用引擎/渲染框架/模型加载库 | 只有 GLFW/GLAD/GLM，几何全部手写顶点 |
| 着色器必须是独立文件、运行时读盘编译 | `shaders/scene.vert|frag`、`minimap.vert|frag`，无内联 GLSL |
| 场景几何与贴图全部程序化生成 | 迷宫顶点 + 片元着色器里的 fbm/条纹/网格/哈希，无任何图片 |
| 随机布局、坡道、≥6 条走廊、多转角、≥1 分支、连通 | 41×41 网格递归回溯迷宫 + 房间 + 环路 + 2 条起伏走廊 |
| 第一人称 WASD、碰撞、不穿墙 | 逐轴推进 + 半径 0.32m 圆形碰撞 |
| 雾 | 指数雾 `1-exp(-density·d)` |
| ≥2 个点光源、按距离衰减、与灯管对应 | 每盏灯一个点光源，逐帧取最近 8 个前向光照 |
| 窗口/标题栏显示 FPS 与坐标 | 标题栏每 0.25s 刷新 |
| 右上角小地图 | `Minimap`，独立视口 + 裁剪框绘制 |
| 禁止全屏强闪、血腥、肢体 | 只有灯管缓慢明暗变化与纯黑剪影 |