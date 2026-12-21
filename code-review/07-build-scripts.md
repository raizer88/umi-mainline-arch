# 07 — Review build-scripts (kernel + rootfs)

Scope: build.sh, Makefile, prepare-tree.sh, dtb-only.sh, config-only.sh, mkimage.sh,
multiid-dtb.sh, install-modules.sh, mkinitramfs.sh, mk-arch-rootfs.sh, mk-mini-rootfs.sh.
Confronto con BUILD/RUNBOOK/ARCH-ROOTFS/ARCH-INSTALL. Nessuna build, nessun accesso al telefono.

## ALTA

1. `scripts/build.sh:401-406` — esito `make` perso nel pipeline `make|tee|tail` (exit di `tail`).
   Verifica solo esistenza di Image.gz+DTB base: make fallito dopo averli prodotti (es. errore C
   in driver =y, o `modules` KO) passa e copia artefatti parziali dichiarando successo. Fix: log su file, `rc=$?` esplicito.
2. `scripts/build.sh:218-220,233-234,242-243` — patch kernel necessarie degradate a warning `|| echo`.
   Se falliscono: manca POWER_SUPPLY_PROP_CHARGING_ENABLED, o wrap1 GPI sbaglia EE offset
   (timeout/-ENODEV, commento :226-231), o gpiolib-shared fa fallire tutta la gpiochip. Fix: `exit 2`.
3. `scripts/mkimage.sh:19-28` — "unico entry point" non rigenera initramfs (mai mkinitramfs.sh).
   Dopo modifiche a init/firmware/`--root` il boot-umi.img resta con cpio vecchio (anche rescue/sda29).
   Fix: richiamare mkinitramfs.sh prima del pack, o rifiutare se cpio più vecchio di init/firmware.
4. `scripts/mkinitramfs.sh:106` — `find|cpio|gzip` senza pipefail: exit è di gzip.
   cpio fallito (file sparito/disco pieno) → cpio.gz vuoto/troncato che può passare il gate :117.
   Fix: cpio su tmp con check, poi gzip; o promuovere solo dopo verifica.
5. `scripts/install-modules.sh:49-52` — `modules_install|tail`: fallimento invisibile.
   Se muore a metà, indici depmod incoerenti; segue sync/umount e "== 完成". Fix: log+rc esplicito prima di continuare.

## MEDIA

6. `scripts/build.sh:289-295` — EXTRA_CONFIG `cat` diretto in .config senza filtro anti-malformati (vs :272-286):
   `# CONFIG_X is not set` con coda viene ignorato da kconfig in silenzio. Fix: stessa pulizia FRAG.
7. `scripts/build.sh:61-64,149-152,186-187` — copie DTS/driver con skip silenzioso/`|| true`:
   file mancante in WS → build riuscita senza driver (BATTERY_QCOM_FG/CHARGER_* non coperti dai check :331-389).
   Fix: errore esplicito su sorgente atteso mancante.
8. `scripts/build.sh:411-414` — DTB wifi/plus copiati solo "se esistono", mai verificati dopo make;
   mkimage richiede proprio wifi.dtb: fallimento dtbs solo lì emerge tardi in pack-umi. Fix: elenco DTB attesi + exit.
9. `scripts/config-only.sh:53,61` — `olddefconfig 2>/dev/null` + `config-audit || true`:
   Kconfig rotta → .config non risolta copiata come valida in config-candidate. Fix: propagare stderr/exit.
10. `scripts/config-only.sh:36,53` — toolchain gcc hardcoded, ignora `TC=llvm` di build.sh: candidate diverge
    dalla build reale (CONFIG_RUST/QR spariscono — il tranello descritto a :15-17). Fix: condividere logica TC.
11. `scripts/prepare-tree.sh:24,42-44` — (a) `rm -rf "$DST"` senza guard (vuota/errata → disastro);
    (b) Makefile dtb solo umi+plus, senza wifi né `DTC_FLAGS -@`: DTB pre-build.sh senza __symbols__
    → overlay ABL fallisce in silenzio. Fix: guard DST + allineare a build.sh:246-255.
12. `scripts/mk-arch-rootfs.sh:51`, `mk-mini-rootfs.sh:33` — `mount -o loop` senza check "già montato"
    (install-modules.sh:35 lo fa): stesso MNT condiviso → mount sopra mount / trap che smonta l'altrui.
    Fix: stessa logica mountpoint+flag delle due script rootfs.
13. `scripts/mkinitramfs.sh:106-129` — gate dimensione dopo scrittura in out/: `exit 4` lascia il cpio
    oversize lì e il pack successivo lo riusa (stale, stesso pattern #3). Fix: tmp + promozione solo se OK.
14. `scripts/build.sh:32,45` / `config-only.sh:18,30` — Rust/libclang Alpine-hardcoded
    (`~/.cargo/bin/rustc`, `/usr/lib/llvm22`): altrove RUST_OK=0 e build prosegue senza QR;
    config-only non avvisa nemmeno. Fix: warning/fallimento esplicito se la config richiede RUST.

## BASSA / discrepanze doc-codice

15. `docs/RUNBOOK.md:228`, `ARCH-ROOTFS.md:112-113` documentano `--no-panic-test`/`--test-panic N`:
    mkinitramfs.sh li rifiuta (`未知参数` exit 1). Fix: implementare le opzioni o correggere le doc.
16. DTB default incoerenti: dtb-only.sh:15 compila umi+plus, prepare-tree due, build.sh tre
    (BUILD.md:44 dice "tre"): rischio wifi.dtb stale. Fix: un'unica lista condivisa.
17. `Makefile:30` — `cd scripts` relativo: `make -f <path>/Makefile` da altra cwd lancia wsl
    nella cwd sbagliata. Fix: percorso assoluto del repo. Bassa (uso documentato è da repo root).
18. `scripts/multiid-dtb.sh:26,36-38` — msm-id espansi via sed ma mai riverificati; blocco python
    di "复核" vuoto con `|| true`: nessuna prova che DST contenga gli id. Fix: grep post-dtc anche su msm-id.
19. `scripts/mkimage.sh:20` — TOUCH=stfts con NAME default sovrascrive boot-umi.img
    (BUILD.md:37 lo vieta, lo script lo permette). Fix: rifiutare nome default con TOUCH!=fts521.
20. `scripts/build.sh:72,91,98,113,190,213` — iniezione Kconfig/Makefile via `grep -q` substring:
    simbolo omonimo preesistente in tree → skip silenzioso del driver. Fix: match ancorato `^config SYM`.

## Pulito (verificato, nessun difetto)

- `dtb-only.sh`: rc per-DTB, log cpp/dtc separati, filtro warning umi — corretto.
- `build.sh:272-286` validazione frag e `:307-396` check_y/check_n(check anche =m)/check_v — coprono il caso storico DRM_MSM=m.
- `mkinitramfs.sh:47-52` gate ASCII su init; soglie dimensione (`:118-119` warn 1.1MiB/hard 1.35MiB coerenti con commento :112-116).
- `mk-arch-rootfs.sh`: `-b 4096` esplicito (:46), shadow sha512 via openssl (:76-92), sshd/autologin coerenti con ARCH-ROOTFS §3.1.

## Da verificare (non decidibile dal solo codice in scope)

- Se `tools/pack-umi.py` (fuori scope) rifiuti cpio oversize/stale e DTB senza __symbols__: mitigerebbe #3/#11/#13/#16.
- Se `tools/config-audit.py` intercetti le righe EXTRA_CONFIG malformate (#6) a valle.
- Idempotenza delle patch python di build.sh su tree già patchata (prepare-tree.sh:20 salta il clone se .git esiste).
- Correttezza valori msm-id/board-id in multiid-dtb.sh:24-26 rispetto al DTB reale e a quanto ABL si aspetta.
