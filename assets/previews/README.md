# 演示素材索引 / Preview provenance

此目录的动图记录项目开发中的实际程序渲染、姿态采样或者浏览器工坊操作阶段。旧版本造型可能有鼻嘴，不能当成当前 V11.3 Beta 的渲染；本目录没有个人照片，也不是 Windows 桌面实机性能记录。V11.3 的窗口动作 GIF 由对应的 `window_reaction_test.cpp`、C++20 从实际原生渲染器输出，504 个完整与裁切渲染场景的等价性检查通过；其帧序列按固定间隔合成为 GIF。

| 文件 | 版本 / 用途 |
| --- | --- |
| `window-reactions-v113.gif` | V11.3 Beta 当前原生无鼻嘴三种窗口反应，离屏 |
| `V11.3-无嘴哈气-原生对照.png` | V11.2 / V11.3 原生开闭嘴对照 |
| `selection-workshop-v113.gif` | V11.3 Beta 发布前真实 Chromium 工坊示例编辑，七阶段 19.7 秒 |
| `idle-habits-v8.gif` | V8 六种待机动作历史离屏演示 |
| `portal-v8.gif` | V8 掉洞与追踪坠落历史离屏演示 |
| `window-reactions-v9.gif` | V9 三种窗口动作历史离屏演示 |
| `edge-peek.gif`, `pounce.gif`, `ime-return.gif` | V10.x 历史四向探头、蓄力与输入法退场 |
| `window-return.gif`, `mouse-return.gif`, `follow-comparison.gif` | V10.x 历史回程与普通跟随对照 |
| `photo-to-texture-v11.gif` | V11.0 公开虎斑参考到原生全身纹理离屏演示 |
| `neck-seam-v111.png` | V11.1 头颈材质过渡修复 |
| `ear-tail-v112.png` | V11.2 耳尾连续深度诊断 |
| `tone-levels-v112.png`, `tone-comparison-v112.gif` | V11.2 自适应色阶静态与动态原生比较 |

### 来源与授权

- [Tabby kitten profile standing facing right](https://commons.wikimedia.org/wiki/File:Tabby_kitten_profile_standing_facing_right.jpg)，Dcoetzee，Public Domain。用于 `photo-to-texture-v11.gif` 及 `selection-workshop-v113.gif` 的公开虎斑照片。
- [Gray-Brown Tabby Cat](https://commons.wikimedia.org/wiki/File:Gray-Brown_Tabby_Cat.jpg)，Miscellaneous contributor，CC0。用于 `neck-seam-v111.png`、`ear-tail-v112.png`、`tone-levels-v112.png`、`tone-comparison-v112.gif` 的参考纹理。
- 项目示例皮肤其余公开参考照片及授权见 [examples/README.txt](../../examples/README.txt)。
- 动作演示中的猫咪模型及生成代码遵循本项目及上游的 [MIT 许可](../../LICENSE)，原始声明见 [LICENSE-upstream.txt](../../LICENSE-upstream.txt)。

README 更新时仅新增公开文档展示素材，不修改对应发行 ZIP 的内容或历史标签。
