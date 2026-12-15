# LG V30 云编译套件（GitHub Actions）

不需要本机装 Linux、交叉编译器、WDK 之外的东西，直接把这一包推到 GitHub，
让 GitHub 的 runner 编出 `boot-joan.img`，然后下载下来刷机。

## 一、仓库结构（保持原样，别改目录层级）

```
.github/workflows/build-joan.yml   ← 云端流水线
patches/dsdt.asl                   ← 已修改并验证过的 DSDT 源码
patches/panelcfg.asl
patches/cust_touch.asl
patches/cust_audio.asl
patches/joan.fdf
README.md
```

## 二、5 分钟跑通

1. 在 GitHub 新建一个仓库（**建议 Public**，Actions 分钟数不限；Private 每月 2000 分钟也够）。
2. 把本目录**全部内容**（含 `.github` 隐藏目录）提交并推到 `main` 分支：

```bash
cd gh-build-kit
git init
git add -A
git commit -m "LG V30 joan ACPI patches + cloud build"
git branch -M main
git remote add origin https://github.com/<你的用户名>/<仓库名>.git
git push -u origin main
```

> Windows 上 `git add -A` 会包含 `.github`；如果你用资源管理器复制，注意别漏掉这个隐藏目录。

3. 打开仓库 → **Actions** 标签 → 左侧 `build-boot-joan` → 右侧 **Run workflow** → 分支选 `main`，模式保持 `RELEASE` → **Run workflow**。
4. 等 15–30 分钟（首次要拉 edk2 全家桶 + 编 BaseTools + 编 iasl）。
5. 跑完后进这次 run 页面底部 **Artifacts** → 下载 `boot-joan-RELEASE.zip`，里面是：
   - `boot-joan.img` ← 刷机用
   - `dsdt.aml` ← 可用于复核

## 三、流水线做了什么

| 步骤 | 内容 |
|---|---|
| 2 | 装 `gcc-aarch64-linux-gnu`、`iasl` 依赖、`nasm`、`gettext` |
| 3 | 从 ACPICA 源码编一份**新版 iasl**（和我本地验证用的 2026 版一致，避免发行版自带老 iasl 的行为差异） |
| 4 | `git clone -b new edk2-msm8998` + `--recursive` 拉全部子模块 |
| 5 | 把 `patches/` 下 5 个文件覆盖进去，并打印 `joan.fdf` 中 HP SSDT 的残留情况 |
| 6 | `iasl` 单独编 `dsdt.aml`，**有 Error 会当场失败**，不会带着坏表往下走 |
| 7 | `./build.sh -d joan` 出 FV → `boot-joan.img`（顺手把 `-Werror` 降级，规避老 edk2 配新 GCC 的已知报错） |
| 8 | 上传 artifact |

## 四、常见失败与处理

- **第 4 步超时**：子模块很大（edk2 + edk2-platforms + openssl），偶尔会卡。直接重跑一次即可。
- **第 7 步报 `build: command not found` 或 `edksetup.sh: No such file`**：说明子模块没拉全，重跑第 4 步（把 `--depth 1` 去掉再试）。
- **第 7 步报某个 `.c` 的 warning as error**：本 workflow 已对 `tools_def.template` 做了 `-Werror → -Wno-error` 处理；若还报，把该 sed 换成 `sed -i 's/-Werror[^ ]*//g'`。
- **第 6 步报 `\_SB.PCI0.MOD2 does not exist`**：说明 `patches/dsdt.asl` 没覆盖成功（检查第 5 步日志里的 `cp -v` 输出）。
- **产物为空**：`boot-joan.img` 在 `src/` 根目录，`build.sh` 成功后一定存在；`if-no-files-found: error` 会直接让 job 红掉，不会静默成功。

## 五、拿到 img 之后

```bash
adb reboot bootloader
fastboot flash boot boot-joan.img
fastboot reboot
```

只动 boot 分区。刷前务必备份原 boot（TWRP 临时启动 → 备份 Boot）。
刷完在 Windows 里验收：假电池 “SR Real Battery” 消失、出现 `STFT0400` / `NXP9872` 两个未识别设备、亮度可调。

## 六、想验证 ACPI 而不刷机

第 8 步的 artifact 里带了 `dsdt.aml`，可以：
- 丢进 Windows 的 `iasl -d` 反汇编，肉眼确认 `TSC1._CRS`、`GPU0.BLCP`、`PMBT._STA`；
- 或用 RW-Everything / ACPI dump 工具在现有系统里对比旧表，确认改动点。
