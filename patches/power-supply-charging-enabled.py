#!/usr/bin/env python3
"""给 6.12 的 power_supply 核心加一个属性：POWER_SUPPLY_PROP_CHARGING_ENABLED。

厂商 smb5 充电驱动（qcom_pm8150b_charger.c，来自 zhaoyuanwang123/armbian 的
sm8250-7.2 补丁 0037）用了这个属性，主线没有。补法就是两行：枚举里加一个，
sysfs 属性表里加一个（顺序和枚举一致）。

    python3 patches/power-supply-charging-enabled.py \
        include/linux/power_supply.h drivers/power/supply/power_supply_sysfs.c

幂等：已经有了就什么都不做。
"""
import os
import stat
import sys
import tempfile


def prepare(path, anchor, ins, what):
    """读 path 并决定要不要打补丁，返回 (path, 新文本或 None)。

    只认要插入的那一行原样出现（ins）算"已经打过"，注释里提到
    CHARGING_ENABLED 不算；锚点和已插入行都没有就 SystemExit。
    本函数只读不写：两个文件都先 prepare 过，主流程才落盘，
    这样第二个文件缺锚点时第一个文件不会被单独改掉。
    """
    with open(path, encoding="utf-8") as f:
        text = f.read()
    if ins in text:
        print(f"   {path}: 已经有 CHARGING_ENABLED，跳过")
        return path, None
    if anchor not in text:
        raise SystemExit(f"!! {path}: 找不到锚点 {what}: {anchor!r}")
    return path, text.replace(anchor, anchor + ins, 1)


def write_atomic(path, text):
    """经同目录临时文件 + os.replace 写回，写一半失败不会留下半截文件。"""
    mode = stat.S_IMODE(os.stat(path).st_mode)
    fd, tmp = tempfile.mkstemp(dir=os.path.dirname(os.path.abspath(path)),
                                prefix=".patch-", suffix=".tmp")
    try:
        with os.fdopen(fd, "w", encoding="utf-8") as f:
            f.write(text)
        os.chmod(tmp, mode)
        os.replace(tmp, path)
    except BaseException:
        try:
            os.unlink(tmp)
        except OSError:
            pass
        raise


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    hdr, sysfs = sys.argv[1], sys.argv[2]

    # 先对两个文件都 prepare（只读）：任一文件缺锚点都不会落盘
    results = [
        # include/linux/power_supply.h: 枚举
        prepare(hdr,
                "\tPOWER_SUPPLY_PROP_MANUFACTURE_DAY,\n",
                "\tPOWER_SUPPLY_PROP_CHARGING_ENABLED,\n",
                "enum power_supply_property"),
        # drivers/power/supply/power_supply_sysfs.c: 属性表
        prepare(sysfs,
                "\tPOWER_SUPPLY_ATTR(MANUFACTURE_DAY),\n",
                "\tPOWER_SUPPLY_ATTR(CHARGING_ENABLED),\n",
                "power_supply_attrs[]"),
    ]

    # 两个文件都没问题，再逐个原子写入
    for path, text in results:
        if text is not None:
            write_atomic(path, text)
            print(f"   {path}: 已写入 CHARGING_ENABLED")
