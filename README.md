# CatCurseNew / CatCursor Lite

当前版本：**V10.2**。面向 Windows 10 / 11 x64 的原生猫咪鼠标伴侣。小猫跟随指针、与鼠标互动，能看尾巴、踩奶、睡觉、偶尔掉进洞里，也会对窗口开关和最小化作出不同反应。基于 [CatCursor-Native](https://github.com/Nemo-TuTu/CatCursor-Native) 的 Lite 分支继续开发。

**无需安装器、管理员权限或常驻第三方运行时。** 仓库提供完整 C++ 源码、模型绘制代码、应用图标、构建与自检脚本；发布的 Windows x64 程序可以直接运行。

## V10.2 重点更新

- **恢复日常跟随**：普通鼠标移动重新采用 V10 原控制器的速度、距离和步态；特殊动作结束才短暂启用限速回程。走到指针附近后，即使指针仍在连续移动，也会平滑交回正常跟随，不再持续用慢跑追赶模式。静止时保留原有自然站稳和待机。
- **扩展 Windows 11 微软拼音兼容**：不再把没有 Win32 caret 或没有可见顶层候选 HWND 直接视作未输入。可信系统宿主发现覆盖其原生子窗、UIA 桌面直接子元素及限定系统桥接子树，并监听官方 IME/转写菜单显隐发现提示。若标准候选 ID 不可用，只在可信中文输入宿主、实际 UIA/Win32 光标邻近、紧凑的横向候选选择结构同时成立时回退。较宽候选栏及其尾部小型翻页/工具按钮均可通过，不把普通输入框、预测栏、Emoji、剪贴板或任意浮窗当成候选栏。
- **诊断 v3**：若仍未触发，使用同目录 Check-IME.cmd。每个检测周期都会记录发现和拒绝各阶段的计数，即使没有找到窗口，也能区分系统宿主、UIA 映射、官方 ID、候选结构与光标几何。Win32 caret 缺失时只取得前台活动 UIA 光标或邻近文字范围的屏幕矩形，不读取字符、正文、键盘事件、标题、Name 或 Value。没有上传机制，普通运行不写日志。

真实 Windows 11 浏览器输入法仍需实机复测；不能把离线几何/策略测试和 Windows x64 编译成功视为真实机器兼容性的证明。详见 [IME-COMPATIBILITY.txt](IME-COMPATIBILITY.txt)。

![普通跟随逐帧对比：V10 / V10.1 / V10.2](assets/previews/follow-comparison.gif)

## 保留的 V10.1 动作预览

所有 GIF 均由实际项目光栅器生成，而非桌面录屏。

| 窗口动作回程 | 鼠标蓄力动作回程 |
| --- | --- |
| ![窗口哈气完毕跑回鼠标](assets/previews/window-return.gif) | ![蓄力落地追赶实时鼠标](assets/previews/mouse-return.gif) |

**四方向屏幕外探头（跳出、左右张望、正视、闭眼哈欠、缩回，再自然返场）：**

![真实外缘探头四方向预览](assets/previews/edge-peek.gif)

保留 V10 候选窗退场与蓄力变速：

| 候选窗结束：跳下再走 | 右键蓄力：慢起快跳慢落 |
| --- | --- |
| ![候选窗动态预览](assets/previews/ime-return.gif) | ![扑击速度对比](assets/previews/pounce.gif) |

## 1. 下载并运行

在 Windows 上：

1. 打开本仓库，点绿色 **Code → Download ZIP**。若有正式发布包，也可下载其 Windows x64 ZIP。
2. 先完整解压到一个自己有写权限、以后不会随便移动的目录，例如 `%LOCALAPPDATA%\CatCursor`。不要直接在 ZIP 内启动。
3. 双击解压后的 `CatCursor.exe`。如果正在使用旧版本，请先从旧版托盘退出。
4. Windows 任务栏右下角出现猫咪图标；若图标被折叠，点击托盘的 **^** 展开。

也可以使用 Git：

```powershell
git clone https://github.com/Solstica/CatCurseNew.git
Set-Location .\CatCurseNew
Start-Process -FilePath ".\CatCursor.exe"
```

发布文件为未签名程序，请先确认源码和下载来源。如果系统安全策略阻止执行，可按下文从源码自行构建，不需要关闭 SmartScreen、杀毒软件或其他安全功能。

## 2. 设置开机自启动

不需要再写启动脚本、建立启动文件夹快捷方式或配置任务计划。

1. 先把程序放在上述固定目录，启动 `CatCursor.exe`。
2. 右键托盘猫图标。
3. 点击 **开机自启动**，再次打开菜单确认出现勾选。
4. 此后登录当前 Windows 用户账户时，Windows 会启动该路径的程序。无需管理员权限，不影响其他用户账户。

如需关闭自动启动，在同一菜单再次点击 **开机自启动**，确认取消勾选。注意 **退出** 只关闭当前这次运行，不会关闭下一次登录时的启动项；**暂停并恢复系统指针** 也不会关闭启动项。

如果更换版本、移动文件夹或卸载，请优先在旧版取消开机启动，再退出旧版。在新目录启动新版后重新开启。程序只在注册的路径指向当前 EXE 时显示勾选，因此如果旧版文件已经被移走，未勾选不一定意味着没有历史启动项。

在普通 CMD 或 PowerShell 中，可只读确认注册结果：

```cmd
reg query "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v CatCursor
```

正常值是带引号的 `CatCursor.exe` 绝对路径，也可在 Windows 设置的启动应用页面检查启用状态。

若旧路径已经失效，且确定该条是自己要删除的旧 CatCursor 启动项，可用以下命令清理这**一个值**，然后重新注册新版：

```cmd
reg delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v CatCursor /f
```

不要删除整个 Run 项、修改其他应用的启动配置，或将程序注册成系统服务。

## 3. 使用和个性化

右键托盘猫图标可调整毛色、大小、帧率上限、指针样式和自动行为。「动作预览」可直接查看动作，不需要先实际操作其他应用。

| 日常场景 | 猫咪动作 |
| --- | --- |
| 鼠标移动或静止 | 跟随、踩奶、歪头、香箱、洗脸、睡觉等 |
| 长时间待机或真实屏幕外边缘停留 | 跳出屏幕、探头左右张望、闭眼打哈欠、缩回隐藏；指针进屏内后自然跳回。相邻显示器共享边界不触发。 |
| 左键拖拽 | 毛线球互动 |
| 右键按住拖动再松开 | 蓄力扑击：起步较慢、中段加速、着地前减速 |
| 输入法候选窗出现 / 结束 | 猫跳向候选窗右侧可用的位置（空间不足时回退至安全位置）；候选栏关闭并经确认后先跳下来，再走回指针附近；输入期间正常挪鼠标不离开候选栏 |
| 关闭浏览器标签或普通窗口 | 弓背、炸毛、压耳、露牙哈气（无声） |
| 最小化窗口 | 困惑地歪头 |
| 打开普通独立窗口 | 走近并探鼻嗅嗅 |

- 如不希望改变系统指针：**指针样式 → 保留系统指针**。
- 不希望猫出现在全屏游戏里：启用 **全屏/游戏自动静默**。
- 不希望猫对窗口变化作反应：取消 **对窗口操作做反应**。原有实现默认开启。
- **跟随输入法候选窗（小狼毫 / 微软拼音）**：可随时取消。微软拼音兼容检测在 V10.1 扩大为三类严格验证的候选控件：微软标准固定 ID（IME_Candidate_Window，枚举可见匹配项）、已知旧候选 View/Host 配对、可信系统输入宿主内靠近实际中文输入光标且有多个可选择控件的紧凑现代横行。原生 IME show/hide/change 只提供定位线索，不作为候选证明。避免把整个 TextInputHost、预测栏、emoji、剪贴板当作候选。传统 HKL 与实际 TSF 配置不一致时，精确标准 ID/旧 View 仍可低频发现。不读取候选词，不保证所有 Windows 版本和输入法主题均支持。
- 浏览器标签页依赖 Windows UI Automation 能否识别浏览器原生标签栏，不支持的布局可能不触发。具体动作与兼容范围见当前包的 [README.txt](README.txt)。

### 动作结束后的回程（V10.1）

- 哈气、歪头、新窗探索、蓄力扑击等动作结束后，猫从最后实际显示位置起步，按实时鼠标目标选择走或跑；目标移动时及时改道，直到正常爪距再恢复跟随，不因超时直接跳到鼠标。
- 修复控制器原先远距离位置裁切导致的瞬移，短按扑抓、滚轮、甩动、毛线球和拖动仍保留原姿势/特效。切屏时转换物理坐标而不是以相同 DIP 数字重新解释。
- 真实边缘专用出屏/探头/隐藏不受普通追赶限制；在隐藏时不占用连续绘制。故意掉洞奇遇和候选窗短跳落地再步行保留。

### 微软拼音仍未触发怎么办

先确认托盘「跟随输入法候选窗（小狼毫 / 微软拼音）」已勾选。使用普通非全屏的记事本，切换微软拼音，输入几次无关紧要的拼音并保持候选窗短暂可见。V10.1 曾有 Windows 11 现代微软拼音仍未命中的实测反馈。V10.2 扩展了可信系统宿主和 UIA caret 几何、宽扁候选条及正常按钮判定；尚未在实际 Windows 11 环境确认最终修复结果。

仍未触发时，退出猫咪程序，打开此前未触发的同一应用空白输入框（或用记事本作对照），双击 `Check-IME.cmd`，按提示启动后切回测试输入框，在 20 秒内测试候选出现、选择关闭、再出现。该程序不改变任何设置，不读取输入文字，不需要管理员。结果仅写本目录的 `ime-diagnostic.log`，包含可信宿主类别、窗口类、固定 ID 类别、控件类型、数量、布局代码、边界矩形及每层的命中/拒绝计数。日志不包含窗口标题、候选字、按键、Name/Value/Text、用户路径等；不会联网，不自动上传。自行查看后再决定是否把日志发来。普通运行不写此日志，不应提交日志到仓库。

### 隐私与资源占用

本项目是本地原生程序，使用 Windows 的鼠标、窗口事件与只读辅助功能接口。没有网页正文、标签标题、网址、剪贴板或输入内容收集逻辑，不添加键盘记录、不向其他进程注入代码、不拦截真实鼠标操作。输入法适配只检查布局、可信系统宿主、候选控件固定标识符/类型/选择结构与屏幕矩形；必要时读取活动 UIA 光标范围的几何坐标，不读取任何实际文字。偏好保存在 EXE 同一目录的 `preferences.txt`，无须帐号或登录网站。

任务管理器中可能看到同名的两个 CatCursor 进程：常驻程序与轻量崩溃恢复守护进程，后者负责主程序异常退出后恢复系统指针。正常退出时两者随之结束。源码没有启动 Windows Search 索引的逻辑。

## 4. 暂停、退出、更新与卸载

- 临时暂停：托盘 → 暂停并恢复系统指针。再点恢复即可。
- 完全退出：托盘 → 退出。如果系统指针仍异常，确保常驻程序退出，再运行 `Restore.cmd`。该命令将系统光标重新载入。
- 更新：先关闭旧版自启动并退出，正常情况下可将旧 `preferences.txt` 复制到新目录；在新版确认设置和自启动。不要两版同时运行。旧目录可暂时留着回退。
- 卸载：取消开机自启动，退出，确认指针恢复，然后删除自己安装的程序目录即可。

## 5. 从源码构建

### Windows 原生（MSVC）

安装 Visual Studio 或 Visual Studio Build Tools，选择 **使用 C++ 的桌面开发** 工作负载，包含 x64 MSVC 工具和 Windows SDK。从仓库根目录执行：

```powershell
.\build.ps1
```

这是仓库自带的构建脚本：定位 `vswhere.exe`、加载 `vcvars64.bat`，编译 `src/resource.rc` 及 `src/main.cpp`，将目标输出到根目录的 `CatCursor.exe`，中间文件在 `build/`。构建前先退出已运行的程序。

如果本机 PowerShell 执行策略不允许此脚本，可以打开 **x64 Native Tools Command Prompt for VS**，到仓库根目录后直接使用同等入口（不需要更改全局脚本策略）：

```cmd
if not exist build mkdir build
pushd src
rc.exe /nologo /fo "..\build\resource.res" resource.rc
popd
cl.exe /nologo /std:c++20 /EHsc /O2 /MT /utf-8 /DUNICODE /D_UNICODE /DNDEBUG /Fo"build\main.obj" /Fe"CatCursor.exe" "src\main.cpp" "build\resource.res" /link /SUBSYSTEM:WINDOWS /MANIFEST:NO
```

资源编译若报错，请先修复后再继续编译 C++。

### Zig 交叉编译

原有发布包使用 Zig 0.14.1 / C++20，支持在 Linux 等主机生成 Windows x64 PE 程序。安装匹配的独立工具链后，按仓库的 [build-zig.txt](build-zig.txt) 从项目根目录运行。需要 Python 的 `ziglang` 包时，建议在专用虚拟环境中固定版本（`ziglang==0.14.1`）。

### 自检和测试

请先退出常驻程序，再运行相应的测试：

- `Check-v10.2.cmd`：推荐；顺序运行下面两组独立的合成候选窗/退场、动作及普通窗口事件检查。
- `Check-v8.cmd`：旧动画、边缘、候选窗跳跃及掉洞回归（独立模拟测试窗）。
- `Check-v9.cmd`：临时普通窗口的显示、最小化、恢复、销毁，以及真实动画预览绘制。结果保存在本地 `v9-test.log`。
- `Bench.cmd`：约 10 秒渲染性能诊断，结果为本地 `bench.log`。这个测量不保证每台设备的屏幕实际刷新率。
- V10 额外提供 ime_candidate_test.cpp、perch_return_test.cpp、pounce_timing_test.cpp，可验证候选窗过滤、跳下再走的衔接与右键扑击速度曲线；它们不是 Windows 实机 IME 兼容性证明。
- [Tests.txt](Tests.txt) 记录本版本已经验证及尚未实测的内容；后续新增的诊断入口也以当前版本测试说明为准。

诊断文件、鼠标个性及用户设置不应提交到公共仓库。V10 已执行：14 项输入法策略测试；382 个候选窗返程步态采样（30/60/144 Hz）；1000 个速度曲线采样与 18 个扑击场景；504/672/492 帧旧功能回归及 Windows x64 交叉编译。真实 Windows 桌面、微软拼音和浏览器兼容性尚未实测；离屏绘制测试不能代替这些实测。

## 6. 项目结构及来源

- `src/`：Win32 入口、鼠标与桌面事件、姿态模型、光栅器、帧率控制和动画模块。
- `assets/`：应用程序图标与资源。
- 根目录 `*.cpp`：不依赖桌面的 C++ 回归测试及验证工具。
- `build.ps1` / `build-zig.txt`：可重复的两种构建入口。
- [AGENT.md](AGENT.md)：从 AI/Codex 等代理安装、启动、取消自启动的工作流程。
- [AGENTS.md](AGENTS.md)：维护、测试、提交与隐私约束。

本项目基于 Nemo 的 [CatCursor-Native](https://github.com/Nemo-TuTu/CatCursor-Native) 及其上游 CatCursor 继续修改，遵循 MIT 许可。完整原始声明保留在 [LICENSE](LICENSE) 和 [LICENSE-upstream.txt](LICENSE-upstream.txt)。各版本的动作融合和验证工作见包内说明。

---

**English quick start:** Download/extract the Windows x64 package, run `CatCursor.exe`, then use the tray menu. Enable or disable the per-user login startup via **开机自启动**; **退出** stops the current session, **暂停并恢复系统指针** pauses it, and `Restore.cmd` restores system cursors after exit. The executable is unsigned. No elevation or installer is required. See `build.ps1` / `build-zig.txt` for source builds.
