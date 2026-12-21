#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""cs35l41-ignore-pup.py — don't fail power-up when PUP/PDN status never comes.

Both CS35L41 amps on the Mi 10 power up and play, but never raise the PUP/PDN
done bits in CS35L41_IRQ1_STATUS1. The driver polls for 100 ms and then fails
the DAPM event with -ETIMEDOUT, so the sound card never starts.

Downgrade the timeout of both polls to a warning and carry on; other errors
still fail. Same idea as patch 0007 of miercolesvd/nura-mi10-umi-port.

Run after the kernel tree exists:
    python3 patches/cs35l41-ignore-pup.py
"""
import io
import os
import sys

TREE = os.environ.get("TREE", "/root/linux")
P = os.path.join(TREE, "sound/soc/codecs/cs35l41-lib.c")

# Marker introduced only by the new NEW below (the -ETIMEDOUT-only guard).  The
# old version downgraded every poll error, so a tree patched by it still has the
# warn text and used to be reported as "already patched".  Split so grep for the
# marker matches the emitted C line, not this assignment.
MARK = "if (ret == -ETIMEDOUT) " "{"

OLD = """\t\tret = regmap_read_poll_timeout(regmap, CS35L41_IRQ1_STATUS1,
\t\t\t\t\tint_status, int_status & pup_pdn_mask,
\t\t\t\t\t1000, 100000);
\t\tif (ret)
\t\t\tdev_err(dev, "Enable(%d) failed: %d\\n", enable, ret);
"""

NEW = """\t\tret = regmap_read_poll_timeout(regmap, CS35L41_IRQ1_STATUS1,
\t\t\t\t\tint_status, int_status & pup_pdn_mask,
\t\t\t\t\t1000, 100000);
\t\tif (ret == -ETIMEDOUT) {
\t\t\t/*
\t\t\t * Both amps on the Xiaomi Mi 10 never raise the PUP/PDN
\t\t\t * done bits, yet power up and play. Don't fail the DAPM
\t\t\t * event over it.
\t\t\t */
\t\t\tdev_warn(dev, "Enable(%d): no PUP/PDN status (%d), continuing\\n",
\t\t\t\t enable, ret);
\t\t\tret = 0;
\t\t}
"""

# What the previous version of this script inserted: same warning, but it
# swallowed every poll error instead of only the timeout.
PREVIOUS = """\t\tret = regmap_read_poll_timeout(regmap, CS35L41_IRQ1_STATUS1,
\t\t\t\t\tint_status, int_status & pup_pdn_mask,
\t\t\t\t\t1000, 100000);
\t\tif (ret) {
\t\t\t/*
\t\t\t * Both amps on the Xiaomi Mi 10 never raise the PUP/PDN
\t\t\t * done bits, yet power up and play. Don't fail the DAPM
\t\t\t * event over it.
\t\t\t */
\t\t\tdev_warn(dev, "Enable(%d): no PUP/PDN status (%d), continuing\\n",
\t\t\t\t enable, ret);
\t\t\tret = 0;
\t\t}
"""


def main():
    if not os.path.isfile(P):
        sys.exit("missing %s (set TREE to the kernel tree)" % P)
    src = io.open(P, encoding="utf-8").read()
    if MARK in src:
        print("already patched")
        return
    fresh = src.count(OLD)
    stale = src.count(PREVIOUS)
    if fresh == 0 and stale == 0:
        sys.exit("anchor not found; source differs from v6.12")
    # A tree patched by the previous version has PREVIOUS instead of OLD, so it
    # gets upgraded rather than skipped (or rejected as an unknown source).
    src = src.replace(OLD, NEW).replace(PREVIOUS, NEW)
    io.open(P, "w", encoding="utf-8").write(src)
    print("cs35l41: %d PUP/PDN poll(s) downgraded to a warning"
          % (fresh + stale))


main()
