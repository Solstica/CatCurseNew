<h1 align="center">CatCursorNew · 猫咪指针</h1>
<p align="center">
  <strong>一只会追着鼠标跑、偷偷溜出去玩，也能换上自己毛色的桌面小猫。</strong>
</p>
<p align="center">
  Windows 10 / 11 x64 · 原生 C++ / Win32 · 免安装 · 离线照片贴图工坊 · MIT
</p>
<p align="center">
  <a href="https://github.com/Solstica/CatCursorNew/releases/tag/v11.2.0"><strong>稳定版 V11.2.0</strong></a>
  · <a href="https://github.com/Solstica/CatCursorNew/releases/tag/v11.3.0-beta.1"><strong>测试版 V11.3.0 Beta 1</strong></a>
  · <a href="https://github.com/Solstica/CatCursorNew/releases">全部版本</a>
</p>

<p align="center">
  <img src="assets/previews/window-reactions-v113.gif" alt="最新三栏动画：关闭窗口哈气、最小化歪头、打开窗口好奇靠近" width="780">
  <br>
  <sub>V11.3 Beta · 同版原生光栅器离屏演示：关闭 / 最小化 / 打开，不画鼻嘴。</sub>
</p>

CatCursorNew 是在 [CatCursor-Native](https://github.com/Nemo-TuTu/CatCursor-Native) 的轻量原生桌面猫基础上持续开发的 Windows 鼠标伴侣。小猫会根据鼠标、窗口操作和输入法候选窗改变行动，也会在空闲时自己玩耍；照片工坊则可以把图片中的毛色、花纹和眼色映射到原来的猫咪模型上。程序不依赖安装器、管理员权限或常驻第三方运行时。

| 快速导航 |
| --- |
| [下载与版本选择](#下载与版本选择) · [安装运行](#安装运行) · [动作与交互](#动作与交互) · [照片贴图工坊](#照片贴图工坊) · [托盘设置](#托盘设置) · [兼容性与常见问题](#兼容性与常见问题) · [开发与测试](#开发与测试) · [项目历史与许可](#项目历史与许可) |

## 下载与版本选择

**日常使用优先选择稳定版。** 当前 main 包含 V11.3 Beta 的源码；Beta 仍待 Windows 实机复测，不是新的稳定发布。

| 版本 | 适合谁 | 获取文件 |
| --- | --- | --- |
| **V11.2.0 · Stable / Latest** | 想使用四阶贴图、耳尾连接修复及原有全部鼠标动作，暂时不需要自由涂选工坊 | [Windows x64 完整包](https://github.com/Solstica/CatCursorNew/releases/download/v11.2.0/CatCurseNew-V11.2-Texture-win64.zip) |
| **V11.3.0 Beta 1 · Pre-release** | 想使用绿红笔刷、套索、缩放、撤销、自动预览，以及只保留眼部的简化猫脸 | [Windows x64 完整包](https://github.com/Solstica/CatCursorNew/releases/download/v11.3.0-beta.1/CatCurseNew-V11.3-Selection-win64.zip) |

两个 Release 均包含 EXE、离线工坊、示例皮肤、源码与自检工具；ZIP 和 README 中的版本主体相对应。两个公开发布附件已与对应原始交付包逐字节核对。需要校验下载时，通过 PowerShell 的 `Get-FileHash -Algorithm SHA256 <ZIP路径>` 对照下列 SHA-256。

<details>
<summary>完整包 SHA-256 校验值</summary>

| 版本 | SHA-256 |
| --- | --- |
| V11.2.0 | `a078a7b89f57b1f0c602a8782657651c9d223e995c773750e2558cc255d4f91b` |
| V11.3.0 Beta 1 | `d4211d278fc2cb2294fc752cb4e72e48a0b522e270454108caba312e92e8d597` |

</details>

## 安装运行

1. 从上表下载对应的 **Windows x64 完整包**。
2. 若旧版正在运行或已设置自启动，先在旧版托盘关闭自启动，再退出。不要同时运行两版。
3. 将压缩包完整解压到固定、可写的目录，例如 `%LOCALAPPDATA%\CatCursor`，保留 EXE 与 HTML、assets、examples 等文件的相对位置。
4. 双击 `CatCursor.exe`。任务栏右侧没有看到猫图标时，点击托盘的 **^** 展开隐藏图标。
5. 右键托盘猫图标，调整毛色、大小、指针样式；在「动作预览」下可以马上试玩不同动画。

程序是未签名的原生 EXE，请确认下载地址为当前项目的 GitHub Release。若系统策略不允许执行，可自行从公开源码构建；不需要关闭 SmartScreen 或杀毒软件。

## 动作与交互

猫咪不是固定播放 GIF 的悬浮挂件。动作由实时鼠标位置、窗口事件和内部姿态控制器驱动，回程、走路和特殊动作之间会尽量连续衔接。

### 日常动作

| 六种日常习惯 | 随机掉洞奇遇 |
| :---: | :---: |
| <img src="assets/previews/idle-habits-v8.gif" alt="踩奶、看尾巴、歪头、香箱坐、背对屏幕甩尾、屏幕边缘探头" width="500"> | <img src="assets/previews/portal-v8.gif" alt="猫走入洞口、从鼠标上方落下并随实时鼠标转向" width="365"> |
| V8 历史离屏演示：延续至当前版本的待机习惯 | V8 历史离屏演示：猫会追着移动的落点，着地再走 |

| 场景 | 表现 |
| --- | --- |
| 鼠标移动 | 小猫根据距离与目标移动，在近处停稳；V10.2 恢复了普通跟随的步态和速度 |
| 鼠标静止 | 轮流洗脸、舔毛、歪头、踩奶、看尾巴并伸爪、香箱坐、背对屏幕甩尾，随后休息或睡觉 |
| 持续左键拖动 | 生成毛线球与小猫互动 |
| 右键按住拖动再松开 | 蓄力扑击，先慢起、空中加速、着地减速 |
| 五连击 | 触发短跳 |
| 随机洞口 | 小猫可能停下观察，走向一旁的紫色洞口，从鼠标上方快速坠落、空中乱抓并随鼠标转向，着地后继续走 |
| 屏幕边缘 | 跳出屏幕并探头、左右张望、打哈欠、缩回；鼠标回到屏内后自然返回，不把相邻显示器共享边界视为外缘 |

以下动图均来自项目实际渲染路径的演示或离屏动作采样，**不是 Windows 桌面实录，也不是实际帧率测量**。较早的动图用于展示延续至今的行为，脸部造型及毛色可能与 Beta 不同。

| 四方向边缘探头 | 右键蓄力扑击 |
| :---: | :---: |
| <img src="assets/previews/edge-peek.gif" alt="屏幕上下左右四方向的跳出、探头及返回" width="440"> | <img src="assets/previews/pounce.gif" alt="右键蓄力扑击的起跳速度与落地对照" width="330"> |

### 输入法与窗口

| 操作 | 猫咪表现 |
| --- | --- |
| 小狼毫 / 微软拼音候选窗出现 | 跳向候选窗右侧可用位置，空间不足时寻找安全位置；候选窗关闭并确认后，先跳下、再走回鼠标 |
| 关闭普通窗口或支持的浏览器标签页 | 弓背、炸毛、压低耳朵、无声哈气；Beta 不再额外画鼻子、嘴、牙或舌 |
| 最小化窗口 | 困惑地左右歪头 |
| 打开独立普通窗口 | 好奇走近并作嗅探动作。新标签页、普通切换等不当作新的独立窗口 |

| 候选窗退场与返回 | 窗口反应后的回程 |
| :---: | :---: |
| <img src="assets/previews/ime-return.gif" alt="候选窗结束后跳下并步行返回" width="420"> | <img src="assets/previews/window-return.gif" alt="哈气后从实际位置跑回鼠标的历史动画" width="420"> |

窗口、候选窗和蓄力动作结束后，小猫从最后实际位置开始按实时鼠标目标走或跑，鼠标中途改向也能继续跟随；不采用到时直接跳回的捷径。普通移动已切回 V10.2 的正常追随速度。

<details>
<summary>展开：V9 窗口动作与 V10.2 跟随移动的历史逐帧对比</summary>

<p align="center">
  <img src="assets/previews/window-reactions-v9.gif" alt="V9 的关闭、最小化、打开窗口三栏历史离屏动画" width="720">
  <br>
  <sub>V9 历史窗口反应：当时保留鼻嘴的造型，Beta 的新版造型见首页首图。</sub>
</p>

<p align="center">
  <img src="assets/previews/follow-comparison.gif" alt="V10、V10.1 和 V10.2 普通指针跟随的实际渲染逐帧比较" width="490">
</p>
<p align="center">
  <img src="assets/previews/mouse-return.gif" alt="蓄力扑击后追随实时移动鼠标" width="500">
</p>

</details>

---

## 照片贴图工坊

从托盘选择 **打开照片贴图工坊…**，或双击 EXE 同目录下的 `PhotoCoatStudio.html`。使用较新的 Edge / Chrome 等浏览器直接打开本地 HTML 即可，无需启动服务或连接网络。PNG、JPG、WebP 图片不超过 **18 MB**。

### 1. 给自己的猫换毛色

1. 导入自己的图片，或使用工坊内的公开示例；框选 / 涂选需要保留的部分。
2. 确认头部与左右眼定位；Beta 还可以校正鼻尖作为源照片局部清理的定位点。
3. 选择分割方式、色阶、漫画化程度与边界清晰度。
4. 在分割漫画、UV 图集和小猫动作预览中检查效果。V11.2 需要点击生成；V11.3 Beta 停止编辑后自动更新。
5. 导出 **.cattex**，然后右键桌面猫托盘图标 → **导入照片皮肤 (.cattex)…**。导出的 PNG 图集仅用于查看，并不是桌面导入格式。

猫咪照片最适合作为纹理来源；动漫、人物、其他动物和抽象图案也可以尝试，需要手动调整选区与关键点。工坊不会把人物骨骼、五官或服装形状重建到猫身上。

<p align="center">
  <img src="assets/previews/photo-to-texture-v11.gif" alt="公开虎斑猫照片经过分割、漫画化及全身贴图后原生模型转身" width="760">
  <br>
  <sub>V11 历史离屏演示：从一张公开虎斑猫照片，到可以转身的全身纹理小猫。</sub>
</p>

### 2. 四阶贴图与眼色

工坊使用保边处理、OKLab 感知色空间与自适应多阈值分级，将同一照片的亮度纹理简化成较清晰的层次，同时保留色相及空间花纹。**默认四阶**，可选择柔和原版、二阶、三阶、六阶，独立调整漫画化强度（默认 76%）和边界清晰度（默认 65%）；柔和模式停用新增锐化控制。

原图转化为连续的全身 UV 纹理，而非只替换几个预置毛色区块。照片未覆盖的背面和部分肢尾采用邻近纹理延展，并非真实三维重建。本版延续 V11.1 的头颈过渡和 V11.2 的耳尾连续深度采样，骨架和遮挡顺序保持不变。虹膜外圈可随源图颜色增强，原有眼神、瞳孔、高光和眼睑动作保留。

示例均为三张公开参考照片的柔和、四阶输出，详见 [examples/README.txt](examples/README.txt)，也可直接导入例子目录中的 `.cattex`。

<p align="center">
  <img src="assets/previews/tone-levels-v112.png" alt="同一只猫在原版柔和、二阶、四阶和六阶量化下的纹理差异" width="720">
  <br>
  <sub>V11.2 历史对照：同一张公开参考照片，四阶让毛发层次更易辨识，同时保留原有颜色。</sub>
</p>

<p align="center">
  <img src="assets/previews/tone-comparison-v112.gif" alt="V11.2 原版柔和和四阶纹理的原生动态比较" width="680">
  <br>
  <sub>原生动态对比，历史离屏演示。</sub>
</p>

<details>
<summary>查看 V11.1 头颈接缝、V11.2 耳尾深度修复的原生诊断</summary>

| V11.1：头颈接缝 | V11.2：耳尾遮挡 |
| :---: | :---: |
| <img src="assets/previews/neck-seam-v111.png" alt="头颈白色边带修复前后的原生渲染对比" width="500"> | <img src="assets/previews/ear-tail-v112.png" alt="耳尾薄环边缘连续深度修复的原生诊断" width="500"> |

上述对照来自早期原生光栅器诊断，用于说明延续至今的材质修复，并非新版本 Windows 实机截图。

</details>

### 3. V11.3 Beta：像画图一样做选区

<p align="center">
  <img src="assets/previews/selection-workshop-v113.gif" alt="V11.3真实离线工坊绿红涂选、笔刷、放大与撤销七个操作阶段" width="760">
  <br>
  <sub>V11.3 Beta 工坊真实浏览器操作阶段：先加选，再扣除，放大精修，撤销后预览和贴图随之恢复。</sub>
</p>

在工坊左侧主画布上方选择绿色 **＋ 加入选区** 或红色 **− 减去选区**。新笔画与之前的区域累积形成一个不规则选区，可以留下多个互不相连的部分；不必为了修正耳廓而重新框整只猫。

| 工具 / 操作 | 用途 |
| --- | --- |
| 圆笔、柳叶笔 | 自由补画毛发边缘；柳叶笔两头收尖，适合窄部位 |
| 自由套索 | 沿不规则轮廓圈出区域 |
| 猫脸形、圆形、方形、矩形 | 快速构造基础区域，继续加选或扣除 |
| 橡皮 | 仅擦除当前选区，不改动原始照片 |
| 滚轮、双指、＋／− | 放大或缩小；「适应」返回整张照片 |
| 空格拖动、中键、「移动」 | 平移画布，不改变选区 |
| 笔径滑条、`[` / `]` | 调整笔刷直径 |
| Ctrl / Cmd + Z；Ctrl / Cmd + Shift + Z | 撤销、重做；最多保存最近 100 个可撤销编辑 |

- 已经选中的位置再加选不会重复加深；要选择整个猫的一小部分，可点「从空白画起」，然后用绿色笔画。
- 「猫脸形」是选区工具，而「头部定位框」、双眼和鼻尖是纹理分析定位，两者互不替换。
- 停笔后漫画图、UV 和猫咪预览自动更新。生成或换图解码期间禁止导出过期结果；损坏图片会恢复上张图及选区。选区历史仅属于当前图片，关闭页面不会自动保存。
- 一份共享选区遮罩用于漫画化、UV 生成与展示，不会因为移动定位框或重新分割而填回已扣去的毛发区域。

### 4. V11.3 Beta：无鼻嘴的简化小猫

<p align="center">
  <img src="assets/previews/V11.3-无嘴哈气-原生对照.png" alt="原生光栅器对比 V11.2 和 V11.3 张嘴哈气样式" width="690">
</p>

新版桌面猫与工坊预览不再绘制鼻、嘴、牙、舌，延续原有的眼部表情、弓背、压耳、气线和眨眼；叫声及哈欠相关的原动作节奏仍保留。本项目的哈气动画是无声的。

新皮肤生成时会先对照片鼻垫、鼻唇线和嘴角做局部毛色补纹；可独立选是否清理源照片里的双眼。若位置不正确，移动定位点后重新观察效果。原版 `.cattex` 格式（CATUV101）保持兼容；旧纹理上烘入的鼻嘴并不会被擅自修改。在工坊打开「在本地清理旧 .cattex 并另存」，或打开 [LegacyFaceClean.html](LegacyFaceClean.html)，可修正脸部局部并另存，不会覆盖原皮肤或改动其余五个图块及眼圈信息。

## 托盘设置

无需编辑配置脚本；所有日常操作都位于 Windows 托盘的猫咪图标。

| 设置项 | 说明 |
| --- | --- |
| 黑猫 / 橘猫 / 三花猫 | 切换三种内置毛色；也可以恢复内置毛色 |
| 小 / 中 / 大 | 三档小猫显示尺寸 |
| 指针样式 | 可选绿色逗猫棒或保留系统指针 |
| 动作预览 | 查看洗脸、舔毛、哈欠、边缘探头、踩奶、看尾巴、歪头、香箱、背坐甩尾、掉洞及三种窗口反应 |
| 帧率上限 | 自动高刷 / 60 FPS（推荐）/ 30 FPS（省电）；上限不是硬件性能承诺 |
| 全屏/游戏自动静默 | 全屏场景自动暂停猫咪，减少干扰 |
| 跟随输入法候选窗 | 开关小狼毫与微软拼音候选窗行为 |
| 对窗口操作做反应 | 开关新窗、最小化和关闭窗口/标签的自动动作 |
| 偶尔自己去看洞 | 关闭随机洞口后，仍可手动预览该动作 |
| 静置 45 秒后暂停睡眠动画 | 长时间不动时停止连续睡眠动画 |
| 开机自启动 | 将当前 EXE 注册为当前用户登录启动项 |
| 暂停并恢复系统指针 / 退出 | 暂停可恢复；退出关闭本次运行 |

### 开机启动、升级与卸载

- 开机自启动：在固定目录启动程序并勾选「开机自启动」。再次点击取消。**退出程序不会取消下一次自动运行**，暂停也不会。
- 更新前取消旧路径的启动项、退出程序，再在新目录完整解压和运行。旧 `preferences.txt` 可在两版均退出后复制到新目录。旧皮肤建议先备份 .cattex，再通过新版本托盘导入。保留旧文件夹便于回退。
- 要卸载，先取消自启动、退出，再删除自己的安装文件夹。指针若未恢复，确认小猫已退出后双击 `Restore.cmd`。

<details>
<summary>核验失效的旧启动路径</summary>

```cmd
reg query "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v CatCursor
```

正常值应为对应 EXE 的绝对路径。如果旧文件已移动，托盘未勾选不一定表示不存在旧启动项。可在 Windows 启动应用设置或仍在旧目录的程序中关闭相应项目。只有确定该值是自己要删除的旧 CatCursor 启动项时，才清理单项：

```cmd
reg delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v CatCursor /f
```

不要删除整个 Run 项，也无需配置计划任务或系统服务。

</details>

## 兼容性与常见问题

**输入法候选窗为什么没有反应？**

先确认对应的托盘开关已开启，在非全屏的记事本上测试。V10.2 扩展可信 Windows 输入宿主、微软标准候选 ID、旧候选视图和现代候选横栏识别；必要时检查实际 UIA / Win32 光标的屏幕矩形，但不会读取输入的文字。短暂闪现、非标准主题、缺少无障碍结构的系统配置仍可能无法匹配。Windows 11 微软拼音的所有版本与主题尚未完成实机覆盖。

若仍不能触发，退出常驻程序，运行同目录 `Check-IME.cmd`，按提示在约 20 秒内打开、关闭及重新打开候选窗。检查同目录 `ime-diagnostic.log`，自行查看再选择是否分享；普通运行不写此日志。详见 [IME-COMPATIBILITY.txt](IME-COMPATIBILITY.txt)。

**浏览器关闭标签不哈气？**

原生窗口事件与浏览器标签关闭是两个检测路径。标签检测依赖前台浏览器提供的标准 UI Automation 标签结构，确认其标签实际减少后才触发；重排、切换、拖出标签或网页中的关闭按钮不等同于关闭。某些垂直标签栏、定制布局、提权窗口、批量关闭或事件缺失的浏览器可能漏报，不会简单按坐标猜测。

**照片贴图导出后没有变化，旧皮肤能不能用？**

确认生成完成，导入文件为 `.cattex`，而不是 PNG。Beta 若继续往已被选中的区域加选，图集可能合理地保持不变；点减选或从空白画起可更清晰地理解变化。旧 .cattex 直接兼容。工坊通过 WASM 运行和 EXE 同源的骨架及光栅器；不支持 WASM 的浏览器仍可生成和导出皮肤，但不能预览原生姿态。

**程序将什么保存在磁盘？**

设置在 EXE 同目录的 `preferences.txt`；当前照片皮肤在 `active-photo.cattex`，使用固定的 CATUV101 格式（384 × 256 RGB + 32 字节头，总大小 294944 字节）。恢复内置毛色会清理活动皮肤副本，不删除你另外导出的文件。损坏皮肤或写入失败时保留旧皮肤。正常运行不保存原始照片，不要求帐号或上传图像。

**两个进程正常吗？它会读取网页或输入内容吗？**

通常有一个主进程和一个轻量的崩溃恢复守护进程，后者用于主程序异常退出时恢复系统指针。程序使用系统鼠标、窗口事件、有限的只读辅助功能接口，不收集网页正文、网址、标签标题、剪贴板或实际输入内容，不新增键盘记录，不向其他进程注入，不吞鼠标点击，也没有启动 Windows Search 索引的逻辑。

## 开发与测试

原生部分是 C++20 / Win32；工坊维护源为自包含的本地 HTML / JavaScript；预览的 C++ 源码与桌面使用同一骨架和渲染器，通过 WASM 编入离线工坊。

### 从源码构建

安装 Visual Studio / Build Tools 的「使用 C++ 的桌面开发」工作负载（x64 MSVC + Windows SDK），关闭运行中的旧版后，在项目根目录执行：

```powershell
git clone https://github.com/Solstica/CatCursorNew.git
Set-Location .\CatCursorNew
.\build.ps1
```

生成根目录 `CatCursor.exe`，编译中间文件位于 `build/`。若需要 Linux 交叉编译，按 [build-zig.txt](build-zig.txt) 使用经验证的 Zig 0.14.1；仅需运行工坊的普通用户无需安装这些开发工具。

<details>
<summary>原生构建脚本受 PowerShell 执行策略限制时</summary>

可以从 **x64 Native Tools Command Prompt for VS** 到仓库目录，直接运行同等 MSVC 编译命令，无需关闭全局安全策略。

```cmd
if not exist build mkdir build
pushd src
rc.exe /nologo /fo "..\build\resource.res" resource.rc
popd
cl.exe /nologo /std:c++20 /EHsc /O2 /MT /utf-8 /DUNICODE /D_UNICODE /DNDEBUG /Fo"build\main.obj" /Fe"CatCursor.exe" "src\main.cpp" "build\resource.res" /link /SUBSYSTEM:WINDOWS /MANIFEST:NO
```

</details>

工坊与预览开发、重编 WASM 和真实浏览器自动化测试见 [workshop/README.md](workshop/README.md)。目录结构如下。

```text
src/                  Win32 入口、动作控制、猫咪骨架与原生绘制
assets/previews/      实际渲染生成的历史与当前视觉演示
examples/              公开来源示例皮肤与引用声明
PhotoCoatStudio.html   离线照片贴图工坊
LegacyFaceClean.html   Beta 的旧皮肤局部清理工具
workshop/              WASM 预览入口、重编脚本、浏览器回归
*.cpp / *.cmd          原生回归及 Windows 自检入口
history-v112/         V11.2 原版说明与测试记录（历史快照）
```

### 自检入口

退出常驻猫后运行，避免影响正常工作。日志只写本地，请勿提交真实用户配置、活动皮肤和诊断文件。

| 工具 | 用途 |
| --- | --- |
| `Check-v10.2.cmd` | 汇总模拟边缘、输入法、窗口事件和自然回程等自检 |
| `Check-v8.cmd` | 边缘、旧动画及掉洞回归 |
| `Check-v9.cmd` | 创建临时窗口、触发显示/最小化/恢复/销毁与动作绘制 |
| `Check-IME.cmd` | 候选窗定位诊断，不读取真实输入文字 |
| `Bench.cmd` | 约 10 秒的原生绘制性能诊断（不等于屏幕实测帧率） |
| `Check-photo.cmd` | 将一个 .cattex 拖到脚本上，输出 15 张原生样图、不更改活动皮肤 |

### 已验证与尚待实机确认

| 检查 | 结果 / 范围 |
| --- | --- |
| 原有边缘探头 | 历史回归 672 个四边四角离屏采样完整保留猫的主体 |
| V11.3 浏览器工坊 | 发行时的真实 Chromium 离线回归验证选区并/减、套索、笔径、缩放、撤销和重做、三处预览、有效导出与坏图恢复 |
| 浏览器与原生预览 | 19 个相同姿态共比较 1,154,440 像素，alpha 相同；RGB 仅有 5 个像素相差 1/255 |
| V11.3 无鼻嘴 | 144 对原生姿态开闭嘴产生零像素差异，眨眼与气线仍保留 |
| 旧猫皮肤 | 两版共 12 个示例，各 240 帧，共 2,880 帧离屏渲染；旧格式兼容 |
| 发布构建 | Windows x64 PE32+ GUI 交叉编译通过；两版 ZIP 原包校验完整 |
| Windows 真机 | **尚待复验** 托盘、DPI、多屏显示、真实微软拼音/浏览器事件覆盖、触摸屏及重启持久化；离屏和 Chromium 自动化验证不能替代这些检查 |

具体测试及边界见 [Tests.txt](Tests.txt)、[V11.2 测试记录](history-v112/Tests.txt)。发行标签中的 `SHA256SUMS.txt` 对应原始发布包；main 后续文档和说明演示升级不改变已发布资产。

## 项目历史与许可

| 版本阶段 | 主要变化 |
| --- | --- |
| V8 | 日常小动作、自然掉洞、小狼毫回程帧率、外缘探头 |
| V9 / V9.2 | 窗口/标签反应，面部表情与 GIF2 造型 |
| V10 / V10.1 | 输入法动作与扑击节奏、回程连续性、外缘探头整理 |
| V10.2 | 恢复正常跟随，扩大微软拼音发现及诊断范围 |
| V11.0 | 首版离线照片工坊，全身 UV 皮肤与虹膜色彩映射 |
| V11.1 | 头颈材质过渡，保留原骨架形状和透明度 |
| **V11.2（稳定）** | 耳尾深度连续采样、四阶等明度量化、边界清晰度 |
| **V11.3（Beta）** | 自由并/减选区、缩放撤销实时编辑，原生无鼻嘴表情、清理旧皮肤工具 |

完整历史资料保留：[V8](V8-README.txt)、[V9.2](V9.2-README.txt)、[V10](V10-README.txt)、[V10.1](V10.1-README.txt)、[V11.2 完整说明](history-v112/README.md)、[V11.3 原发布版文档](https://github.com/Solstica/CatCursorNew/blob/v11.3.0-beta.1/README.md)。

本项目由 Nemo 的 [CatCursor-Native](https://github.com/Nemo-TuTu/CatCursor-Native) 以及上游 CatCursor 演进而来，沿用 MIT 许可，并保留原项目版权与声明：[LICENSE](LICENSE) · [LICENSE-upstream.txt](LICENSE-upstream.txt)。公开示例照片的具体来源、授权及用途见 [examples/README.txt](examples/README.txt)。历史演示中使用的虎斑猫参考为 Dcoetzee 的 [Tabby kitten profile standing facing right](https://commons.wikimedia.org/wiki/File:Tabby_kitten_profile_standing_facing_right.jpg)（Public Domain）；色阶、接缝与耳尾修复对照的棕灰旋纹猫参考为 [Gray-Brown Tabby Cat](https://commons.wikimedia.org/wiki/File:Gray-Brown_Tabby_Cat.jpg)（CC0）。上述演示素材均来自公开参考图或原生渲染，无个人照片。详见 [演示素材来源说明](assets/previews/README.md)。维护者工作流见 [AGENT.md](AGENT.md) / [AGENTS.md](AGENTS.md)。

---

**English quick start:** Choose the [stable V11.2.0](https://github.com/Solstica/CatCursorNew/releases/tag/v11.2.0) or [V11.3.0 Beta 1](https://github.com/Solstica/CatCursorNew/releases/tag/v11.3.0-beta.1). Extract the Win64 ZIP, close any older instance and run `CatCursor.exe`. Use the tray menu to change the coat, pointer and actions. Open the local `PhotoCoatStudio.html` to create a .cattex coat; import it through the tray. No installer, admin rights or image upload is required. Current Beta still needs real Windows compatibility testing.
