# Apptrack

一个基于 **Qt Widgets + SQLite** 的桌面应用使用时长统计工具（Windows）。

它会定时采样当前系统中的窗口与前台应用，按天记录各应用的前台/后台时长，并在界面中展示今日概览与趋势统计。

## 功能概览

- 实时采样应用状态（默认每秒一次）
- 统计并区分：
  - 前台使用时长
  - 后台驻留时长
- 今日主界面展示：
  - 当前前台应用
  - 今日前台总时长
  - 应用排行表
- 统计弹窗展示：
  - 近 30 天每日前台时长柱状图
  - 近 6 个月每月前台时长柱状图
- 系统托盘支持：最小化到托盘、托盘菜单打开/退出
- 中文界面与 Qt 翻译资源支持

## 技术栈

- **C++17**
- **Qt 5/6**（Widgets / Sql / Charts / LinguistTools）
- **SQLite**（本地存储）
- **Windows API**（窗口枚举、前台窗口、进程路径、图标提取）

## 项目结构

- `main.cpp`：程序入口、翻译加载、仓储初始化、主窗口启动
- `apptracker.*`：采样调度与跟踪主流程
- `windowenumerator.*`：Windows 窗口与进程信息采集
- `usagerepository.*`：SQLite 表结构、写入与查询
- `appui.*`：主界面（今日统计、应用表、托盘交互）
- `appdialog.*`：统计弹窗（近 30 天/6 个月图表）
- `appvisuals.*`：应用图标提取与缓存
- `appmodels.h`：核心数据模型定义

## 构建与运行

### 依赖

请确保已安装：

- CMake 3.16+
- Qt（含 Widgets、Sql、Charts、LinguistTools 模块）
- 可用的 C++17 编译器（Windows 推荐 MSVC）

### 构建示例

```bash
cmake -S . -B build
cmake --build build --config Release
```

构建完成后运行 `Apptrack` 可执行文件即可。

## 数据存储说明

- 数据库文件名：`usage.db`
- 存储位置：Qt `QStandardPaths::AppDataLocation` 对应目录（若不可用则回退到用户主目录下 `Apptrack`）
- 核心表：`daily_app_usage`
- 默认保留最近 30 天数据（旧数据会自动清理）

## 统计口径说明

- 采样周期内：
  - 当前前台应用累计到 `foreground_seconds`
  - 其他已识别应用累计到 `background_seconds`
- 跨天时间段会自动拆分写入到对应日期
- 仅统计满足可见性等条件的窗口对应应用

## 说明

本项目用于个人时间观察与效率分析，所有数据默认保存在本机本地数据库。
