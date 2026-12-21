# SPDX-License-Identifier: CC0-1.0
#
# Convenience entry points.  Every target is a thin wrapper around a script in
# scripts/ or tools/ so that nothing here is the single source of truth.
#
#   make build      full kernel + DTB build (inside WSL)
#   make dtb        device tree only (fast, ~20 s)
#   make initramfs  rebuild initramfs.cpio.gz only
#   make pack       pack out/boot-umi-<NAME>.img
#   make sizes      show what the last build produced
#   make config     print the effective config of the last build
#
# Override on the command line:  make build TREE=/root/linux JOBS=24
#
# Run from the repository root or use make -C <repo>.  REPO comes from
# $(CURDIR), so `make -f /path/Makefile` from another cwd uses that directory.

WSL_DISTRO ?= umi
TREE       ?= /root/linux
JOBS       ?= 20
TC         ?= gcc
NAME       ?= local

WSL      := wsl -d $(WSL_DISTRO) -u root -e sh
# Single-quote a value for the host shell, including the sh -c script below.
sh_quote = '$(subst ','\'',$(1))'
ENV      := TREE=$(call sh_quote,$(TREE)) JOBS=$(call sh_quote,$(JOBS)) TC=$(call sh_quote,$(TC))
# Absolute repo root: $(CURDIR) is updated by make -C and is already '/' in WSL.
REPO     := $(CURDIR)
# The same directory as the WSL guest sees it.  On the Windows host REPO is a
# drive path (C:/...), so it has to be converted *inside* the guest with
# wslpath.  When make itself runs inside WSL, REPO already starts with '/' and
# converting it again would give /mnt/c/mnt/c/... — hence the conditional.
#
# Known limits, left unhandled on purpose.  Each line says how wide it is, and
# the bracketed bit is what shows it:
#   - $(REPO) is expanded by make *before* the guest sees it, so a '$' in the
#     path is eaten by make and never reaches the shell
#                                                [make -n dtb REPO='/tmp/a$b']
#   - backslash paths (C:\dev\...) have never been exercised on a real guest;
#   - "starts with /" is not proof of WSL: an MSYS/mingw make hands us
#     /c/dev/... , which is passed through unconverted
#                                                [make -n dtb REPO='/c/dev/x']
#   - UNC paths (\\wsl$\..., //wsl$/...) are not translated here at all, and
#     wslpath does not treat them like a drive path;
#   - a host without wsl cannot run the three targets that call $(WSL) —
#     build, dtb, initramfs; pack/sizes/config/clean run locally
#                                                 [grep -n 'WSL)' Makefile]
REPO_WSL := $(if $(filter /%,$(REPO)),$(REPO),$$(wslpath "$(REPO)"))

.PHONY: help build dtb initramfs pack sizes config clean

help:
	@sed -n '2,14p' Makefile | sed 's/^# \{0,1\}//'

build:
	$(WSL) -c $(call sh_quote,cd "$(REPO_WSL)/scripts" && $(ENV) sh ./build.sh)

dtb:
	$(WSL) -c $(call sh_quote,cd "$(REPO_WSL)/scripts" && TREE=$(call sh_quote,$(TREE)) sh ./dtb-only.sh)

initramfs:
	$(WSL) -c 'cd "$(REPO_WSL)/scripts" && sh ./mkinitramfs.sh'

# Runs on this host (not in the guest): pack-umi.py finds out/ next to itself.
pack:
	python "$(REPO)/tools/pack-umi.py" --name $(call sh_quote,$(NAME))

sizes:
	@ls -l "$(REPO)"/out/Image.gz "$(REPO)"/out/*.dtb 2>/dev/null || echo "nothing built yet"

config:
	@grep -E 'CONFIG_(DRM_MSM|DRM_PANEL_XIAOMI_UMI|TOUCHSCREEN_FTS_UMI|I2C_QCOM_GENI)=' "$(REPO)/out/config-effective" 2>/dev/null | sort -u

clean:
	rm -f "$(REPO)"/out/*.img "$(REPO)"/out/Image.gz "$(REPO)"/out/*.dtb
