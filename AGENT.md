# CatCurseNew 安装与启动助手指南

此文件面向帮助最终用户安装 CatCurseNew 的 AI/自动化助手。正常安装不需要任何凭据、浏览器登录、管理员权限、服务或计划任务。开发维护请同时阅读 [AGENTS.md](AGENTS.md)，完整使用说明为 [README.md](README.md)。

## 按用户的请求行动

1. 先确认目标电脑是可操作的 **Windows 10/11 x64**；与用户确认所指的是哪个可写入的目录。未得到实际 Windows 桌面访问时，交付源码或可信 ZIP 和人工操作说明，不声称已执行、已设置自启动或验证了 GUI。
2. 只从 `https://github.com/Solstica/CatCurseNew` 对应仓库下载或使用用户提供的可信发布包。首次取得源码时，确认根目录含源码、许可证、构建文件及对应版本的可执行文件。若提供校验清单，先核对。不要从其他网站获取同名 EXE。
3. 将完整源码包或 ZIP 解压到用户能写入且将长期保留的目录，例如其当前用户 `%LOCALAPPDATA%\CatCursor`。正常使用只需要程序 EXE；保留 `Restore.cmd`、检查脚本和说明有利于恢复与验证。不要把文件散放在系统目录。
4. 如果正在运行旧版，优先使用托盘取消旧版 **开机自启动**（仅当用户希望迁移启动项），然后点击 **退出**。不自动强杀进程。只有用户的目标明确需要替换正在运行的版本时才做迁移。
5. 解析安装目录中实际存在的 `CatCursor.exe` 并启动；检查托盘图标和程序所在路径。不得执行身份不明的文件、修改 Windows 安全策略或提高权限。用户提供预编译文件时先校验和确认其来源；未能取得可信 EXE 则按仓库的构建说明构建。若用户只是要求下载或构建，不代替他运行程序。

## 登录时自启动（仅在用户明确请求时启用）

常驻程序已有完整入口：

- 右键托盘猫图标 → **开机自启动**；
- 再打开菜单验证勾选状态；
- 使用下面的只读命令核对注册的文件路径。

```powershell
reg.exe query "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v CatCursor
```

程序的实际实现位于 `src/main.cpp` 的 `autoStartCommand()`、`isAutoStartEnabled()`、`setAutoStart()`：

- HKCU 的 `Software\Microsoft\Windows\CurrentVersion\Run` 下只有一个名为 `CatCursor` 的 REG_SZ 值，数据为 `"绝对路径\CatCursor.exe"`，包含双引号。
- 菜单已勾选表示该值存在并且恰好指向当前运行的 EXE；若指向旧目录，菜单可能未勾选。
- 取消时仅删除这个值。退出常驻程序并不会取消登录启动。

若 GUI 不可用，但确实连接了用户希望安装的 Windows 电脑、文件来源可信，且用户明确授权设置登录启动，也可以用等价的 PowerShell 操作。先只读检查既有值，禁止不经确认覆盖另一个程序或用户仍想保留的旧版。脚本并不会自动执行；以下示例从实际安装目录运行：

```powershell
$key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$exe = (Resolve-Path -LiteralPath '.\CatCursor.exe' -ErrorAction Stop).ProviderPath
$desired = '"' + $exe + '"'
$old = Get-ItemProperty -LiteralPath $key -Name CatCursor -ErrorAction SilentlyContinue
if ($old -and $old.CatCursor -ne $desired) {
    throw 'An existing CatCursor startup points elsewhere; inspect and confirm migration first.'
}
if (-not (Test-Path -LiteralPath $key)) {
    New-Item -Path $key -ErrorAction Stop | Out-Null
}
New-ItemProperty -LiteralPath $key -Name CatCursor -Value $desired -PropertyType String -Force -ErrorAction Stop | Out-Null
if ((Get-ItemProperty -LiteralPath $key -Name CatCursor -ErrorAction Stop).CatCursor -ne $desired) {
    throw 'Startup registration verification failed.'
}
```

本例只写当前用户自己的启动值，不能作用于用户本机以外的 Linux 容器。没有必要创建第二套自动启动机制；用托盘或上述等价入口之一即可。Windows 的启动应用设置或组织策略仍可能阻止它运行，不能把注册成功等同于已在下一次登录实际执行，也不能绕过策略。

## 取消、移动或卸载

优先使用托盘取消自启动并验证。旧 EXE 已删除时，可查询并确认残留值确实属于 CatCursor，然后由用户授权删除该单值：

```powershell
reg.exe delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v CatCursor /f
reg.exe query "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v CatCursor
```

预期最终查询不再找到该名值。不要删除 Run 注册表键或其他启动项。退出程序并确认系统指针恢复。如果正常退出后指针不正常，可运行安装目录中原有的 `Restore.cmd`。若用户要求卸载，再删除此次安装目录；默认保留用户的个性设置或先确认无需保留。任务管理器中主程序及崩溃恢复进程的两条记录是设计行为。

## 报告结果

告诉用户真实安装路径、是否已启动、是否已核对登录启动注册（以及是否实测过登录）、如何暂停或取消。如实列出未验证情况。未经用户请求不要替他修改系统配置。任何来源不明、被阻止或需要额外权限的步骤，都停在安全边界说明原因，不要求用户关闭防护。

## 输入法问题的本机诊断

若用户主动要求排查微软拼音识别，先正常退出程序，再执行可信包原有的 Check-IME.cmd。请用户在其实际应用的空白输入框内用无敏感内容测试；诊断 v3 仅生成用户本机 ime-diagnostic.log 的几何/固定类型及发现计数。先让用户查看再决定是否共享，禁止直接发布、同步该日志或截图。真实 Windows 未验证时必须如实说明。
