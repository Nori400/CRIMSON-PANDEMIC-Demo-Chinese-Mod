# CRIMSON PANDEMIC Demo 简体中文 Mod

本包是离线简体中文全量精校版 `0.2.1`。适用版本为 Windows x64 Steam Demo，App ID `5237110`，Build ID `26397442`。

## 安装与卸载

1. 退出游戏，把 ZIP 完整解压到任意文件夹。
2. 双击 `Install.cmd`。安装器会从 Steam 库查找 Demo。若提示输入路径，请填写 `CrimsonPandemic.exe` 所在的文件夹。
3. 从 Steam 启动 Demo，在设置的语言下拉框选 **简体中文**。
4. 卸载时先切回原来的游戏语言、退出游戏，再双击 `Uninstall.cmd`。

安装器用游戏程序集的 SHA-256 检查适配版本，并记录它添加的文件。Steam 更新后若校验失败，请使用针对新版本更新过的包。已有另一个 Mod 占用 `version.dll` 时，安装器会保留该文件并提示冲突。

从旧版更新时，先退出游戏并卸载旧版，再用本包的 `Install.cmd` 安装。

## 翻译与运行方式

译文预先生成，游戏运行时直接从本地文件读入。游戏图片里的文字和部分程序内置文字可能仍显示原文。

`0.2.0` 基于本版 Demo 游戏本体的韩、英、日三语原文及 NamuWiki 世界观与角色设定，对全部 26 张本地化表共 15,923 条文本（含此前仅韩文未译的 4 条遗漏条目）进行了全量重译与统一校订：
- 彻底消除旧版机翻中的错译、重复幻觉、中英夹杂及正反义颠倒（如「怨恨」误作「感恩」、「深红试炼」误作「灰褐色Ordeal」、「青」误作「塞卢莱恩」等）。
- 统一全游戏角色名、三大守护机构（青/血/匡）、方舟名、随从团、牺牲者、表象、关键词、属性与设施术语。
- 全量校验占位符 `{0}` 与 Unity 富文本标签 `<color=...>` 100% 匹配闭合。

`0.1.2` 复核了角色名表、暂停和存档提示、常用操作按钮，并同步修订相关图鉴、任务和物品条目。角色「墨色旅人」对应 `Ink Traveler / 먹물 나그네`，地点「墨色次元」对应 `Ink Dimension / 먹물 차원`。暂停菜单的 `Restart from Save` 译为「从最近的存档点重新开始」。

译文参考本版 Demo 的韩/英/日三语原文，世界观与角色身份设定参考下列 NamuWiki 条目。

已在该 Build 的测试副本中验证简体中文选项、切回英文和重启后恢复中文。已验证 Steam 库检测和指定其他目录安装、卸载。软件更新后须重新核对适配情况。

游戏内插入语言选项的代码放在 `source`，字体和第三方许可放在 `licenses`。可分享这个 ZIP，由接收者安装到自己的 Steam Demo。本包包含独立插件、译文和字体。

## 给 Linux / Steam Deck 玩家的安装方法

1.手动复制文件
解压压缩包，把 payload/ 里的 version.dll 和整个 CrimsonChinese 文件夹（保持原大小写），复制到游戏根目录（Steam 右键游戏 → 管理 → 浏览本地文件，放到与 CrimsonPandemic.exe 同级）。
2.添加 Steam 启动项（关键，不加不会加载 version.dll）
Steam 右键游戏 → 属性 → 通用 → 启动选项，填入：
WINEDLLOVERRIDES="version=n,b" %command%
3.启动游戏，进设置把语言切到 简体中文 即可。

如果进游戏后中文变成方块/口口：极少数旧版 Proton/Wine 下 AddFontResourceExW 动态注册私有字体可能不生效，把 CrimsonChinese/NotoSansSC.ttf 复制一份丢进游戏 Proton 前缀的 compatdata/5237110/pfx/drive_c/windows/Fonts/ 目录里就能解决。

- [Steam Demo](https://store.steampowered.com/app/5237110/CRIMSON_PANDEMIC_Demo/)
- [NamuWiki 游戏分类](https://m.namu.moe/w/%EB%B6%84%EB%A5%98%3ACRIMSON%20PANDEMIC)
- [NamuWiki 世界设定](https://namu.moe/w/CRIMSON%20PANDEMIC/%EC%84%A4%EC%A0%95)
- [NamuWiki 角色列表](https://www.namu.moe/w/CRIMSON%20PANDEMIC/%EB%93%B1%EC%9E%A5%EC%9D%B8%EB%AC%BC)
- [NamuWiki C 类牺牲者，含 C-32 墨色旅人](https://namu.moe/w/CRIMSON%20PANDEMIC/%ED%9D%AC%EC%83%9D%EC%9E%90/VIX)
- [MinHook 1.3.4](https://github.com/TsudaKageyu/minhook/releases/tag/v1.3.4)
- [Noto Sans CJK](https://github.com/notofonts/noto-cjk)
