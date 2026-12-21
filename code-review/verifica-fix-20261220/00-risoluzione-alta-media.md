# Risoluzione ALTA + MEDIA — giro r6 (20/12/2026)

36 fix, una card per finding (lane `dsh`, DeepSeek Harness desktop su `commandcode-zdr/deepseek-v4.1-flash`), tutte in stato `review`, nessun commit.
Ogni card ha la sua nota `fix-<id>.md` in questa cartella con: modifica fatta, file:riga toccati, controlli, dubbi.

- ALTA (7): `fix-A1` bootimg recovery offset, `fix-A2` UAF fuel gauge, `fix-A3` fts-umi non compilato, `fix-A4` indice scheda audio, `fix-A5` charge-limit sysfs, `fix-A6` chiavi apk busybox, `fix-A7` gate simplefb.
- 01 tools (12 MEDIA): `fix-01-M1` template recovery, `01-M2` v0 recovery, `01-M3` header version, `01-M4` parse bounds, `01-M5` gzip eof, `01-M6` msm-id revision, `01-M7` dtb.parse bounds, `01-M8` dtb-analyze --ours, `01-M9` dts-check scope, `01-M10` gen-panel token, `01-M11` pack-umi gzip/double DTB, `01-M12` unpack-bootimg validation.
- 02 power (5 MEDIA): `fix-02-M1` set_present cache, `fix-02-M2` standalone reconcile, `fix-02-M3` return/bool, `fix-02-M4` ONLINE retry, `fix-02-M5` APSD retry.
- 03 patches+DTS (5 MEDIA): `fix-03-M1` umi-i2c fuori dal build, `fix-03-M2` fts_probe unwind, `fix-03-M3` fts_resume power, `fix-03-M4` plus.dts pannello, `fix-03-M5` local-mac-address ripristinato.
- 04 build/deploy (7 MEDIA): `fix-04-M1` rootfs guard, `fix-04-M2` Makefile REPO/quote, `fix-04-M3` pstore sed, `fix-04-M4` audio firmware install, `fix-04-M5` ssh placeholder, `fix-04-M6` wpa-late dhcpcd/restart, `fix-04-M7` dtb-only guard.

Verifiche fuori dalle card (Windows, 20/12): `bash -n` su tutti i `scripts/*.sh`, `deploy/*.sh`, `deploy/umi-charge-limit` -> OK; `ast.parse` sui `tools/*.py` -> OK; smoke test `tools/bootimg.py` su file sintetici (v2 recovery offset 12288, v0 rifiutato, template eredita, mismatch header rifiutato, troncato -> ValueError). `git diff --shortstat`: 58 file, +2411/-805 (prima: 56, +1853/-690).

Restano: 20 finding BASSA e le sezioni "Da verificare"; nessuna build C/kernel ne' test su device; alcuni dubbi sono nelle note (API kernel 6.12, caratteri preesistenti in docs/WIFI.md §13, righe inerti `CONFIG_TOUCHSCREEN_FTS_UMI`).
