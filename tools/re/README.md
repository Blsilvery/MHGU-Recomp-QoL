# 反汇编辅助脚本

分析游戏主程序（MHGU 1.4.0，ARM32）用的小脚本，都是 Python 3 + capstone（`pip install capstone lz4`）。
仓库里不放游戏文件：先从自己的游戏里取出 `exefs/main`，用 `nso.py` 解压成 `main.bin`，再把它作为第一个参数传给其他脚本。
`arc_hash.py`、`common_script.py`、`gmd.py` 读的是游戏的数据文件（MHGU Recomp 的 `data\romfs\nativeNX`），不需要 `main.bin`。
地址都是主程序内的偏移（插件里的 `g_main + 偏移`），十六进制，不带 `0x` 也可以。

Windows 上用 `py -P 脚本.py ...` 运行（`-P` 避免当前目录里的同名文件遮住标准库）。

| 脚本 | 用途 | 用法 |
| --- | --- | --- |
| `nso.py` | 解压 NSO 成平坦镜像 | `nso.py main main.bin` |
| `disarm.py` | 反汇编 | `disarm.py main.bin 地址[:条数] ...` |
| `word.py` | 读字；或解析 `ldr rX,[pc,#imm]` + `ldr/add rX,[pc,rX]` 得到 GOT/地址 | `word.py main.bin 地址` / `word.py main.bin 字面量地址,使用地址` |
| `vt.py` | 并排列出几个虚表的前 N 项 | `vt.py main.bin N 虚表1 虚表2 ...` |
| `fstart.py` | 找一条指令所在函数的开头 | `fstart.py main.bin 地址 ...` |
| `xref.py` | 找 `bl`/`b` 到某函数的调用点，并打印调用前几条指令 | `xref.py main.bin 函数 [前几条]` |
| `refs.py` | 找通过 PC 相对加载引用某个 GOT 槽/地址的指令 | `refs.py main.bin 目标 ...` |
| `pcref.py` | 同上的另一种查法（字面量池） | `pcref.py main.bin 目标 ...` |
| `cls.py` | 类名 → DTI → GetDTI → 虚表 | `cls.py main.bin 类名 ...` |
| `owner.py` | 函数 → 所在虚表 → 类名（只对虚函数有效） | `owner.py main.bin 函数 ...` |
| `dtis.py` | 按正则列出类名字符串及其 GOT | `dtis.py main.bin '正则'` |
| `findword.py` | 在镜像里找某个 32 位值 | `findword.py main.bin 值` |
| `movc.py` | 找 `movw/movt` 拼出的常量 | `movc.py main.bin 常量 ...` |
| `scan.py` | 按正则扫描指令操作数 | `scan.py main.bin '正则' [助记符]` |
| `callctx.py` | 某范围内对某函数的调用及上下文 | 见脚本开头 |
| `call_arg.py` | 列出每个调用点给某寄存器传的值（例如找"live"参数为 1 的调用） | `call_arg.py main.bin 函数 r3` |
| `calls_near.py` | 调用 A 之前若干条内也调用了 B 的调用点 | `calls_near.py main.bin A B 条数` |
| `find_style_tests.py` | 找"读风格后和 4 比较"的代码（找炼金相关逻辑时用） | `find_style_tests.py main.bin` |
| `find_weapon_type_writes.py` | 找写装备数据 +0x4D4（武器种类）的指令 | `find_weapon_type_writes.py main.bin` |
| `field_access.py` | 某对象偏移 lo..hi 的字段被怎样访问（`ldrb`/`ldr`/`vldr`…，判断字段大小、是不是指针） | `field_access.py main.bin 2838 2870` |
| `layout_table.py` | 读 HUD 部件类的图层资源表（vtable +0x28 选资源的函数） | `layout_table.py main.bin 函数 ...` |
| `callers.py` | 某地址所在的函数，以及调用这个函数的地方（各自所在的函数）；`=地址` 表示它本身就是函数开头 | `callers.py main.bin 地址 =函数 ...` |
| `field_ops.py` | 某范围内以立即数偏移访问某字段（`[rN, #偏移]`）的指令，可只看某种助记符（如 `str` 找写入）；偏移大于 0xFFF 的用 `field_access.py` | `field_ops.py main.bin 808 0 13f1dec str` |
| `res_id.py` | 资源编号（`0x152960` 用的那种）→ 路径哈希和类型哈希 | `res_id.py main.bin e34b` |
| `arc_hash.py` | 在游戏的 arc 档案里按类型哈希和路径哈希找文件（哈希是 `~crc32(路径)`），可列出或解包 | `arc_hash.py <romfs\nativeNX> 5f6a387f 36d48e30 --extract 目录` |
| `common_script.py` | 打印 rCommonScript 脚本（行号、操作码、参数），例如 `script\facility_camera_motion` | `common_script.py 解包出的文件` |
| `gmd.py` | 按编号打印 GMD 文字表的字符串（游戏取文字用的就是这个编号） | `gmd.py 解包出的文件` |

这些脚本是边分析边写的，判断都比较粗（例如 `fstart.py` 靠找 `push` 指令），结果要回到反汇编里核对。
