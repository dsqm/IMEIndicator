# IMEIndicator

在文本光标左下角显示一个小提示，用来提示当前输入法状态：中英 / 大写 / 键盘布局。
纯 Win32，无依赖，主程序单 exe 即可运行。

## 支持

赞助或支持该项目👇  
https://docs.qq.com/aio/DRWtMY3FQS0ZHRGRG

## 运行

把 `IMEIndicator.exe` 放到想要的位置，右键以管理员身份运行

> 普通权限无法检测管理员程序的中英状态

启动后无 GUI，只在托盘显示一个字母 `I` 图标。

托盘右键菜单：

| 菜单项 | 说明 |
| --- | --- |
| 打开 GitHub 仓库 | 在浏览器打开项目主页 |
| 记录日志 | 开/关调试日志，写到 `<exe 目录>\log\IMEIndicator-<时间>.log` |
| 打开配置文件夹 | 在资源管理器里打开 exe 所在目录 |
| 设置… | 启动 `IMEIndicatorSettings.exe`（需与主程序同目录） |
| 重启程序 | 重新加载配置 |
| 退出 | 退出程序 |

启动参数：

- `--log` —— 启动即开日志（排查问题时不用先去点托盘菜单）
- `--restart` —— 通知正在运行的实例重启。设置程序保存后调它；
  设置程序以普通权限启动、主程序是管理员时会被系统拦下，退出码 2

同一时刻只允许一个实例。重复启动会弹一个提示，可以直接「打开设置」或
「退出正在运行的实例」—— 托盘图标挂不上时（任务栏拒绝注册）这是唯一的操作入口。

## 兼容性

圆点位置取自插入点，各程序暴露插入点的方式差别很大。下表分别说明哪些程序需要专用通道、哪些通用通道即可、哪些目前取不到。

### 专门适配

以下程序的插入点对通用接口不可见，或返回的位置不可用，代码中为其实现了独立通道。

| 程序 | 通用通道的表现 | 适配方案 |
| --- | --- | --- |
| WPS 文字（`wps.exe`，窗口类 `OpusApp`） | GUI 线程无光标；MSAA 无 caret 对象；UIA 在整窗子树中无 TextPattern；IMM 上下文为空（走 TSF） | Word 对象模型 COM：以 `Selection.Range` 与 `ActiveWindow.GetPoint` 求插入点矩形 |
| WPS 演示（`wpp.exe`，窗口类 `PP12FrameClass`） | 光标矩形退化为屏幕原点处的 1×1 假矩形，MSAA 返回同一份数据 | PowerPoint 对象模型 COM：以 `Selection.Type == 3` 判定文本编辑态，再逐字符求框定位插入点，点→像素按线性标定换算 |
| WPS 表格（`et.exe`，窗口类 `XLMAIN`） | 同「通用接口不可见」 | Excel 对象模型 COM，与上两项共用同一套实现 |
| Flutter 应用（焦点控件类名 `FLUTTERVIEW`） | 引擎仅暴露一个 1×1 的文本起点光标；首次拼音上屏后该光标被销毁，同一焦点会话内不再重建，此后其余通道均取不到位置 | 采信该 1×1 锚点（高度记为 1）并缓存；采信前校验其是否落在焦点元素矩形内 |
| GPUI / AccessKit（Argus 等，UIA `FrameworkId` 为 `AccessKit`） | GUI 线程无系统光标；MSAA 无 caret；无 `TextPattern2`；`TextPattern` 单行框只给折叠选区的零宽矩形，空框与多行框不给字符几何 | 单行有文本时采信原始零宽插入点（`uia_sel`）；空框、多行框取不到几何时退到聚焦文本控件左缘、顶缘起一个标准行高（`ak_control`，多行框只近似第一行起点） |
| Chromium / Electron（Obsidian、VS Code、ZCode、GitHub Desktop、Edge 等） | 焦点元素为深层子节点，`isActive` 常为 FALSE，直接读取会取到上一次的选区 | 自焦点元素向上最多 24 层查找文本模式（NVDA 式）；UIA 范围仅接受正常字符格，细条、空、宽块一律改由 MSAA 的 1px 光标条提供 |
| Qt 6 程序（qBittorrent 等） | 输入时 `rcCaret` 为整个主窗口的矩形 | 整窗、超出焦点控件、尺寸退化三种情形判为无效；2×2 退化光标按行高补齐高度 |
| DPI 不感知的老程序（MMC、任务计划程序等） | 偏移量随字符数线性增大 | `rcCaret` 按「窗口 DPI ÷ 显示器 DPI」换算 |
| 管理员权限运行 + WPS | 系统按完整性级别隔离 ROT，管理员进程无法获取普通权限 WPS 的对象 | 由降权桥进程代查 COM（`bridge.c`） |

### 通用通道即可（实测）

下表所列程序均由主程序日志（`caret=hit ... src=`）确认可正常取到插入点，无需专用通道。

| 程序 | 光标通道 |
| --- | --- |
| 记事本（`RichEditD2DPT`）、Notepad3（`Scintilla`）、Directory Opus 编辑框 | GUI 线程光标 |
| Windows Terminal | UIA 选区 |
| Edge、GitHub Desktop、ZCode、DeepSeek Harness | MSAA `OBJID_CARET` |

### 未解决

以下情形无法给出可信位置，或已确认不做处理。

| 程序 / 场景 | 表现 | 成因 | 结论 |
| --- | --- | --- | --- |
| Photoshop、Illustrator 等的画布内文字 | 图片编辑区域内不显示圆点 | 画布上的文字光标由程序自绘，四条通道均取不到，且无可实时查询的对象模型接口 | 暂不适配 |
| 微信：输入框无文字时 | 不显示 | 空输入框没有字符格可锚定，UIA、MSAA 与系统光标均取不到插入点 | 暂不适配 |
| Qt 6 的单行框 / 密码框（KeePassXC 等） | 向左偏约 1–2 个字符格，纵向偏低约一行 | Qt 仅在真实 IME 组合时创建系统光标，此后坐标不再更新；UIA 返回的是上一个已提交字符的字符格，且丢失内边距、忽略垂直居中 | 已评估，暂不适配 |
| WPS 文字：软换行排成多行的段落 | 圆点定位到段落左下角，而非插入点旁 | `GetPoint` 返回插入点所在文本块的范围，多行段落时即为整段 | 单行段落正常，多行待处理 |
| WPS 文字：非折叠选区 | 圆点停留在最后一次的插入点 | 选区不存在插入点，选区包围盒不可作为光标位置 | 设计如此 |

## 已知问题

会造成部分游戏卡顿。可尝试将游戏进程添加至黑名单。

**托盘图标注册失败**：如果程序放在带「低完整性标签」的目录里（某些沙箱工作区会给目录打
`Mandatory Label\Low Mandatory Level`，目录下所有文件继承），非管理员启动时进程会跑在
Low 完整性，无法向任务栏发消息，`Shell_NotifyIcon` 返回拒绝访问 —— 表现为托盘没有图标。
两种解法：以管理员运行（进程提到 High，压过文件标签），或把程序**复制**（不是移动，
同卷移动会保留标签）到普通目录。

## 构建

需要 Visual Studio（MSVC x64）：

```
build.bat      # 产出 bin\IMEIndicator.exe 和 bin\IMEIndicatorSettings.exe
test.bat       # 跑配置层、形状光栅化与图片解码的单元测试
```

中间产物（`.obj` / `.res` / 测试 exe）都落在 `obj\`，`bin\` 只放成品 exe。

许可证 GPL-3.0-or-later，见 `LICENSE`。
