# V11.3 本地工坊：实现与复核

使用者无需安装依赖。双击主目录 `PhotoCoatStudio.html`，或从托盘打开即可；所有图片、笔迹与中间数据都留在当前浏览器页面内。不要将导出的 PNG 当作原生皮肤：原生导入使用 `.cattex`。

**怎么画。** 第一排的绿色「加入选区」与红色「减去选区」决定笔刷和新图形的运算方向。圆笔、柳叶笔和自由套索都可沿照片的不规则边界操作；猫脸形包含耳尖，与下方定位框无关。圆形和方形保持长宽相等，矩形可以拉长。橡皮直接从选区扣除；重新用绿色可补回。「从空白画起」和「恢复起始选区」是显式重置，均可撤销。更换底选分割模式会重算底图并重放手工加减。

**缩放与历史。** 滚轮／两指捏合、＋、− 放大缩小；空格拖动、中键或「移动」平移，「适应」复位。显示的笔刷直径是工作照片像素（最长边 1250），不随视图缩放改变。 `[` / `]` 调整笔刷。Ctrl / ⌘ + Z 撤销，Ctrl / ⌘ + Shift + Z 重做。最近 100 个可撤销编辑共享同一序列，包括整笔笔触、图形、定位点/框、清空与重置；缩放和平移不是选区编辑。每张新照片自带独立历史，关闭页面不会自动保存。

**范围与运算。** 一份全图分辨率的覆盖遮罩接收每次操作；并集取两遮罩最大值，扣除取已有遮罩与笔迹补集的最小值，抗锯齿边界也可重复叠加。只在笔画完成时提交；取消手势／Esc 不留笔迹。展示的高亮、生成的漫画化图像和最终 UV 共用这份遮罩；润色、识别、定位框不会重新填回手动挖掉的区域。源图本来全透明的像素不会被涂实。右侧会在短暂的编辑停顿后更新：支持时使用离线 Worker 运算，抛弃过期结果，有结果前不导出。没有可见选区时只显示内置猫示意，不会导出上一次的纹理。

**预览。** 19 个姿态（正脸、歪头、闭眼、背面、走路 8 帧、哈气 7 帧）直接调用与 EXE 相同的 C++ 骨架和栅格器，包含 V11.2 颈/耳/尾深度修复与 V11.3 无鼻口绘制。C++ 在编译时嵌入为单页内的 WebAssembly，不从网络下载模型，不使用旧图片覆盖。WASM 不可用的浏览器仍可生成、导出皮肤，但不能预览原生动作。工坊不是桌面状态机的完整实时模拟。

**供开发者复核（可选）。** `preview_model.cpp` 是与桌面共用 `../src/` 的预览入口。若替换原生源码，安装已验证的 Zig 0.14.1 后，从项目根目录运行：

```text
python workshop/rebuild_preview.py --zig zig
```

脚本会编译源文件并只替换 `PhotoCoatStudio.html` 中的内嵌模块；不下载任何文件。建议在副本上执行。其余编辑器 JS/CSS 的维护源就是该可读 HTML。

浏览器测试需 Node.js、Playwright 和可用 Chromium（与运行工坊无关）。先建立用于测试输出的空目录，再从项目根目录运行：

```text
node workshop/qa_editor.cjs PhotoCoatStudio.html TEST_OUTPUT
node workshop/qa_extra.cjs PhotoCoatStudio.html
```

若测试 Chromium 不在 Playwright 默认位置，设 `CHROMIUM_PATH` 为测试用浏览器的路径。可选 `CHROMIUM_FLAGS` 是 JSON 字符串数组。测试用临时配置，不使用真实用户的浏览器数据。main QA 输出人工构造的测试皮肤 `QA-export.cattex` 及 19 帧浏览器 RGBA；独立离屏 C++ 可用 `g++ -O2 -std=c++20 -DPREVIEW_CLI -Isrc workshop/preview_model.cpp -o preview-test` 编译，然后将 `preview-test TEST_OUTPUT/QA-export.cattex` 的标准输出与浏览器 RGBA 比较。不同编译目标浮点舍入可能产生极少像素的微小色差。上述验证不等于 Windows 托盘、真实事件、DPI 或 GPU 驱动实机测试。

附加验收：`qa_round_trip.py` 用一张人工红蓝图片从可见按钮录入选区，逐项检查三个预览和保存的皮肤，验证撤销/重做能恢复完全相同的输出；需 Python、Pillow 与 Playwright，测试浏览器可用环境变量 CHROMIUM_BIN 指定。运行方式：`python workshop/qa_round_trip.py PhotoCoatStudio.html TEST_OUTPUT`。`qa_live_switch.cjs` 验证导入新照片解码期间暂停导出、坏图恢复原选区；`qa_preset_walkthrough.cjs` 验证预设全身虎斑上加选、扣除、缩放、橡皮和撤销的真实呈现。后两者均使用 Node.js Playwright，参数同上述主 QA。
