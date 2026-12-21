#!/bin/sh
# SPDX-License-Identifier: CC0-1.0
# fetch-busybox.sh — 取一份 aarch64 静态 busybox（给 initramfs 用）
# x86_64 的 apk 可以跨架构下载包：--arch aarch64 + 显式 aarch64 仓库。
set -e
REL=$(cut -d. -f1,2 /etc/alpine-release)
REPO="https://dl-cdn.alpinelinux.org/alpine/v$REL/main"
echo "== Alpine $REL, 仓库 $REPO"
# 只接受 aarch64 ELF（e_machine=0xb7）：下载被截断/换包时这里就失败
is_arm_elf() {
	[ -f "$1" ] && [ "$(od -An -tx1 -j18 -N2 "$1" | tr -d ' ')" = "b700" ]
}

# 不关闭签名校验：签名/哈希由 apk 校验，失败即停，不吞错误码
fetch() {
	# apk verifica l'indice con le chiavi dentro --root: copiare quelle dell'host nel root appena creato
	if [ ! -d /etc/apk/keys ]; then
		echo "== 错误：/etc/apk/keys 不存在，无法验证仓库签名" >&2
		return 1
	fi
	if ! mkdir -p /tmp/armroot/etc/apk/keys ||
		! cp -a /etc/apk/keys/. /tmp/armroot/etc/apk/keys/; then
		echo "== 错误：无法复制 /etc/apk/keys 到 /tmp/armroot/etc/apk/keys" >&2
		return 1
	fi
	if ! apk add --root /tmp/armroot --initdb --arch aarch64 \
		--repository "$REPO" "$@" >/tmp/apk-fetch.log 2>&1; then
		tail -4 /tmp/apk-fetch.log
		echo "== 错误：apk add $* 失败（仓库/签名/网络）" >&2
		return 1
	fi
	tail -4 /tmp/apk-fetch.log
}

rm -rf /tmp/armroot
mkdir -p /tmp/armroot
if fetch busybox-static && is_arm_elf /tmp/armroot/bin/busybox.static; then
	echo "== OK: /tmp/armroot/bin/busybox.static"
	ls -l /tmp/armroot/bin/
	exit 0
fi
# 退路：动态 busybox + musl 解释器
echo "== 静态包没拿到，退而取 musl + busybox"
if fetch musl busybox && is_arm_elf /tmp/armroot/bin/busybox; then
	echo "== OK: /tmp/armroot/bin/busybox (动态) + musl"
	ls -l /tmp/armroot/bin /tmp/armroot/lib 2>/dev/null || true
	exit 0
fi
echo "== 错误：busybox 未通过校验，/tmp/armroot 不完整" >&2
exit 1
