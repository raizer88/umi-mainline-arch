#!/bin/sh
# SPDX-License-Identifier: CC0-1.0
# prepare-tree.sh — 在 WSL(ext4) 里准备一份「干净」的 linux 树
#
# 为什么不能直接在 D:\ 上编译：
#   D:\project\linux-src 所在目录是大小写不敏感的（Case sensitive attribute disabled），
#   而内核树里存在只差大小写的文件对，例如
#       net/netfilter/xt_connmark.c   (匹配模块)
#       net/netfilter/xt_CONNMARK.c   (target 模块)
#   Windows 检出时后者被吞掉 → 编译 netfilter 会直接报 "No rule to make target xt_CONNMARK.o"。
#   所以必须在 ext4（大小写敏感）上重新检出。
#
# 本脚本用本地 git 仓库 clone 一份到 /root/linux（不需要联网，对象直接走本地 .git）。
set -e

SRC=${SRC:-/mnt/d/project/linux-src}
DST=${DST:-/root/linux}
WS=${WS:-$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)}

if [ -d "$DST/.git" ]; then
	echo "== $DST 已存在，跳过 clone（要重建：rm -rf $DST 后重跑）"
else
	echo "== 从 $SRC clone 到 $DST（ext4，大小写敏感）"
	# 允许清单 / allowlist: after realpath() resolves //, . , .. and symlinks,
	# DST must sit under one of the build roots below.  It is an allowlist and
	# not a denylist because the next line is an rm -rf: "/usr", ".", ".." or
	# "/root//" must not be able to reach anything outside these roots.
	# /home covers /home/<any user>; $HOME is included for builds kept
	# elsewhere (e.g. HOME=/tmp during a test).  Roots that do not exist are
	# skipped instead of failing the check.
	DST_REAL=$(realpath -m -- "$DST")
	ok=0
	for root in /root /home /srv /opt "${HOME:-/root}"; do
		root_real=$(realpath -m -- "$root" 2>/dev/null) || continue
		[ -d "$root_real" ] || continue
		case "$DST_REAL" in
		"$root_real"/?*)
			ok=1
			break
			;;
		esac
	done
	if [ "$ok" != 1 ]; then
		echo "!! DST='$DST' 不安全，拒绝 rm -rf（允许的根：/root /home /srv /opt \$HOME）" >&2
		exit 2
	fi
	# 目标必须是新路径：已存在的东西一律不动。
	# 这条才是挡危险的那一条：走到这里说明 DST 存在**但没有 .git**（有 .git
	# 的树在上面已经「跳过 clone」了），而旧代码会把它 rm -rf 掉 —— 那可能是
	# 任何东西，不只是构建产物。消息里带上允许的根，方便一眼看出边界。
	if [ -e "$DST_REAL" ]; then
		echo "!! DST='$DST' 已存在且不是 git 树，拒绝 rm -rf（允许的根：/root /home /srv /opt \$HOME）" >&2
		exit 2
	fi
	rm -rf "$DST_REAL"
	git clone --no-hardlinks --quiet "$SRC" "$DST"
fi

cd "$DST"
echo "== HEAD: $(git log --oneline -1 --no-decorate)"
echo "== 校验大小写冲突文件是否都在:"
for f in net/netfilter/xt_connmark.c net/netfilter/xt_CONNMARK.c \
	 include/uapi/linux/netfilter/xt_connmark.h \
	 include/uapi/linux/netfilter/xt_CONNMARK.h; do
	if [ -f "$f" ]; then echo "   OK   $f"; else echo "   MISS $f"; fi
done

echo "== 同步 umi 的 DTS"
for f in sm8250-xiaomi-umi-common.dtsi sm8250-xiaomi-umi.dts sm8250-xiaomi-umi-plus.dts sm8250-xiaomi-umi-wifi.dts; do
	cp -f "$WS/dts/$f" "arch/arm64/boot/dts/qcom/$f"
done
MK=arch/arm64/boot/dts/qcom/Makefile
if ! grep -q 'sm8250-xiaomi-umi\.dtb' "$MK"; then
	echo "   Makefile 需要追加 umi 条目"
else
	echo "   Makefile 已有 umi 条目"
fi
# 必须在 if 之外：已经准备好的树上也要补齐 wifi 与 -@。
for d in sm8250-xiaomi-umi sm8250-xiaomi-umi-plus sm8250-xiaomi-umi-wifi; do
	grep -q "$d\.dtb" "$MK" || \
		printf 'dtb-$(CONFIG_ARCH_QCOM)\t+= %s.dtb\n' "$d" >> "$MK"
	# 必须用 -@ 编译：ABL 往 base DTB 上打 dtbo overlay，靠 __symbols__ 解析 &label。
	# 不带 -@ 就没有 __symbols__，overlay 静默失败 → ABL 回 fastboot。
	grep -q "DTC_FLAGS_$d" "$MK" || \
		printf 'DTC_FLAGS_%s\t:= -@\n' "$d" >> "$MK"
done

echo "== 完成。树: $DST"
