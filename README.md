# 第一视角「后室」（Backrooms）低恐场景 — 项目说明文档

计算机图形图像处理上机作业 · C++ / OpenGL 3.3 + GLAD + GLFW + GLM

![运行截图](docs/preview.png)
![坡道场景](docs/preview_slope.png)
![走廊转角](docs/preview_corridor.png)

---

## 一、项目概述

本项目用 **纯 C++ 调用 OpenGL** 实现了一个可自由行走的第一视角「后室」场景：
每次启动随机生成一张连通的走廊迷宫，包含平地、上坡/下坡、多个转角与分支；
墙面是泛黄的旧墙纸、地面是脏旧地毯、天花板是带网格缝的吊顶瓷砖，
荧光灯嵌在天花板上并作为点光源照亮场景，走廊尽头消失在黄色的雾里。

**没有使用任何游戏引擎、渲染框架、模型/场景加载库；没有加载任何外部图片、模型、贴图、音频文件。**
所有几何由代码生成顶点数据，所有纹理由算法在运行时逐像素生成。

## 二、目录结构

```
backrooms/
├── main.cpp              # 主程序：窗口、输入、渲染循环、HUD 小地图、标题栏 FPS/坐标
├── Shader.h              # 着色器封装：运行时从磁盘读取 .vert/.frag 并编译链接
├── Camera.h              # 第一人称相机：鼠标视角 + WASD 位移
├── Scene.h               # 场景：迷宫生成、高度场（坡道）、几何构建、碰撞
├── Textures.h            # 程序化纹理：墙纸/地毯/天花板/荧光灯（值噪声+周期函数+哈希）
├── validate.cpp          # 自检工具（可选编译）：60 个随机种子验证硬性约束
├── shaders/
│   ├── scene.vert        # 场景顶点着色器（独立文件，运行时读盘）
│   ├── scene.frag        # 场景片元着色器：多光源衰减 + 线性雾（独立文件）
│   ├── hud.vert          # 小地图顶点着色器
│   └── hud.frag          # 小地图片元着色器
├── include/
│   ├── glad/gl.h         # GLAD 加载器头（OpenGL 3.3 core）
│   └── glm/              # GLM 数学库（header-only，已随包附带）
├── src/glad.c            # GLAD 加载器实现
├── CMakeLists.txt        # CMake 工程（跨平台，找不到 GLFW 时自动编译自带源码）
├── build.sh              # Linux/macOS 一键编译脚本
├── build_windows.bat     # Windows 一键编译脚本（双击即可）
├── third_party/glfw/     # GLFW 3.4 源码（随包附带，CMake 自动编译，无需手动配置）
└── docs/                 # 运行截图（走廊 / 坡道 / 不同随机布局）
```

## 三、环境部署教程

**GLAD、GLM、GLFW 3.4 源码已全部随包附带**，Windows 下只需安装编译器和 CMake；
Linux/macOS 也可选择用系统自带的 GLFW（自动优先使用）。

### Windows（推荐：VS2022 + CMake，最简单）

 GLFW 3.4 源码已随包附带（third_party/glfw），CMake 会自动把它一起编译，
**不需要**再手动下载/配置老师环境包里的 glfw、glad、glm。

1. 安装 Visual Studio 2022 Community，勾选「使用 C++ 的桌面开发」工作负载。
2. 安装老师环境包里的 `cmake-4.x_64.msi`（安装时勾选 Add CMake to PATH）。
3. 解压本项目，**双击 `build_windows.bat`**，等待编译完成。
4. 运行 `build\Release\backrooms.exe`（shaders 已自动复制到 exe 旁边）。

命令行等价操作：
```bat
cmake -B build -S .
cmake --build build --config Release
build\Release\backrooms.exe
```

### Windows（MinGW-w64，备选）

```bat
cmake -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build
build\backrooms.exe
```

### Linux（Ubuntu/Debian）

```bash
sudo apt install g++ libglfw3-dev libgl1-mesa-dev   # GLM 已随包附带，可不装
./build.sh
cd build && ./backrooms
```

### macOS

```bash
brew install glfw
./build.sh
cd build && ./backrooms
```

> 运行时程序按 `shaders/`、`./shaders/`、`../shaders/` 顺序查找着色器文件，
> CMake 构建会自动把 shaders 复制到可执行文件旁。
> 可选：`./backrooms 303` 用指定种子复现同一张地图（默认每次启动随机）。

## 四、操作说明

| 按键 | 功能 |
|---|---|
| W / A / S / D | 前后左右移动 |
| 鼠标 | 转动视角（自动锁定光标） |
| Shift | 加速走 |
| R | 重新随机生成一张地图 |
| Esc | 退出 |

窗口标题栏每 0.25 秒刷新 **FPS、相机坐标 (x, y, z)、当前种子**；
右上角小地图显示走廊结构（格子亮度代表层高）、玩家位置与朝向。

## 五、硬性约束逐条对照

| 作业要求 | 实现方式与位置 |
|---|---|
| C++ 版 OpenGL，禁止引擎/渲染框架/assimp | 仅 GLFW+GLAD+GLM，手写渲染管线（`main.cpp`），无任何引擎与加载库 |
| 着色器必须是独立 .vert/.frag，运行时读盘编译 | `shaders/` 四个独立文件；`Shader.h::loadFromFile` 用 ifstream 读盘后 glCompileShader |
| 几何全部代码生成；纹理运行时算法生成 | `Scene.h` 生成全部顶点；`Textures.h` 用值噪声(fbm)+周期函数+哈希随机逐像素生成墙纸/地毯/吊顶/灯板，零外部资源 |
| 每次启动随机布局 | `Scene::generate(seed)`，默认以时间作种子；DFS 迷宫 + 15% 额外开口成环 |
| 有上坡/下坡、平地 | 层高沿开口网络传播，每张图 5 处坡道（RISE=1.25m），其余平地；节点高度场保证坡面连续 |
| 不少于 6 条走廊、多转角、至少 1 个分支 | 12×12=144 格全连通迷宫；自检统计走廊直段 ≥6、三叉以上分支格 ≥1（60 种子全通过） |
| 连通、可走通、不掉出地面/不穿天花板/不进几何体 | BFS 全连通；`heightAt` 与地板三角形同一插值，眼睛恒为地面+1.62m（层高 3m）；`canOccupy`+子步 `tryMove` 碰撞 |
| 第一人称相机，WASD 移动 | `Camera.h`（yaw/pitch + 水平位移），`main.cpp` 输入处理 |
| 碰撞/边界约束，不穿墙不穿模 | 墙按「未开口的格边」生成厚板；碰撞按格边开口判定 + 0.36m 身体半径 + 每步 ≤8cm 子步防穿透 |
| 雾（线性或指数） | `scene.frag` 线性雾，4m 起雾、28m 全雾，雾色与清屏色一致 |
| ≥2 个来源明确的点光源，与荧光灯位置对应，距离衰减 | 每格天花板一盏灯（144 盏），逐帧取离相机最近 8 盏传入 shader；`1/(1+0.42d+0.065d²)` 衰减；灯板自发光贴图与光源位置一一对应 |
| 标题栏显示 FPS 与相机坐标，周期刷新 | `glfwSetWindowTitle`，0.25s 刷新 |
| 右上角俯视小地图 | HUD 独立 shader 绘制：墙线、按层高染色的地面、玩家朝向三角 |
| 禁止全屏强闪/血腥/肢解/强恐 | 灯光仅 ±5% 缓慢呼吸式波动（局部、低频）；无 jump scare、无血腥元素 |

## 六、低恐设计（第四节「低恐」）

在满足全部约束的基础上，加入了三个克制的低恐元素：

1. **无尽感**：环路迷宫 + 线性黄雾，走廊尽头永远"看不清、走不完"，靠环境本身制造不安，而非吓人。
2. **灯光呼吸**：荧光灯亮度做 ±5% 的低频缓慢波动，像老化灯管，不产生任何突然闪烁。
3. **远处剪影**：地图深处偶尔立着一个静止的黑色人形轮廓（`Scene::drawSilhouette`），
   只在 10m 外可见、走近会自行缩小消失，永远无法"接触"，无音效无追逐，不构成强恐。

## 七、关键技术实现

- **迷宫与走廊**：DFS 生成树保证全连通，再随机打通 15% 的边形成环路；
  墙只画在「没有开口的格边」上，是有厚度的六面体板，转角自然闭合。
- **坡道与高度场**：层高定义在格子上，渲染高度定义在格点上（相邻格层高平均值），
  地板每格两个三角形，`heightAt()` 与三角形重心插值完全一致——
  脚踩的高度和看到的地面是同一张曲面，因此不会悬空、不会陷地。
- **程序化纹理**：可平铺值噪声（格点索引取模保证无缝）+ fbm 分形叠加做污渍，
  正弦周期函数做墙纸竖纹/地毯织纹，取模距离场做吊顶网格缝，全部 GL_REPEAT 平铺。
- **光照**：片元级 Blinn 简化光照，环境光 + 最近 8 盏点光二次衰减；
  天花板法线朝下天然接收不到多少直射光，用 3.2 倍环境光补偿避免死黑。
- **防穿墙**：碰撞在格边层面判定（开口=可过，无开口=墙），
  位移按 ≤8cm 子步推进并分轴测试，撞墙后可沿墙滑行；帧间隔上限 50ms 防卡顿穿模。

## 八、自检结果

`validate.cpp` 对 **60 个随机种子** 自动验证：
全图连通性（144/144 格可达）、分支存在、坡道存在、走廊直段数量、
高度场跨格连续性（<1cm）、20000 步随机游走不越界/不穿墙/眼高界于地面与天花板之间。

```
==== 自检结果：60 个种子，全部通过（失败项 0）====
```

复现方式：`cmake --build build --target validate && ./build/validate`
