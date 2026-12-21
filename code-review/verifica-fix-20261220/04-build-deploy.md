# Verifica fix 2026-12-20 — build, scripts, deploy, docs

Revisione indipendente del diff `HEAD` sul perimetro indicato. Ho riletto `code-review/07-build-scripts.md`, `code-review/10-script-adb-powershell.md` e `code-review/11-deploy-runtime.md`, poi il diff e il contesto dei file modificati. Nessuna build e nessuna esecuzione degli script. `git diff --check` è pulito. Ho tentato `bash -n` su tutti i file sh, ma la sandbox ha negato l'esecuzione (WSL: `E_ACCESSDENIED`; Git Bash: `Win32 error 5`, «couldn't create signal pipe»): la verifica sintattica non è quindi stata eseguita.

## Esito per file

| File | Fix nel diff | Giudizio |
|---|---|---|
| `Makefile` | `REPO` assoluto, `REPO_WSL`/`wslpath`, target locali con path assoluto, `clean` con `rm -f` | DA CORREGGERE — F6, F14; i limiti su spazi/`$` sono dichiarati, non risolti |
| `initramfs/init` | settori 512 B → MiB: `SZ / 2048`, guardia 1–64 MiB | OK |
| `scripts/build.sh` | exit code di `make` con `rc`, tre DTB obbligatori, errori patch/copy non più ingoiati, gate Rust, validazione `EXTRA_CONFIG`, grep Kconfig/Makefile ancorati | DA CORREGGERE — F4: il gate `check_n FB_SIMPLE` blocca il percorso `simplefb`; il resto del fix è corretto |
| `scripts/config-only.sh` | gate Rust, `TC=gcc/llvm` condiviso con build, stderr di `olddefconfig`, exit di `config-audit` propagato | OK |
| `scripts/dtb-only.sh` | aggiunta `sm8250-xiaomi-umi-wifi` alla lista di default | MIGLIORE POSSIBILE — F11: copia dei DTS ancora silenziosamente saltata; il commento cita inoltre una riga inesistente (`prepare-tree.sh:49`) |
| `scripts/enable-pstore-blk.sh` | rimozione di `blkdev`, `best_effort`, `kmsg_size` prima di riaggiungerli | DA CORREGGERE — F7: il pattern `[^"]*` è greedy e può mangiare il resto della CMDLINE |
| `scripts/fetch-busybox.sh` | niente `--allow-untrusted`, controllo ELF aarch64, errori non più ingoiati, fallback musl+dynamic | DA CORREGGERE — F3: il nuovo trust apk non trova le chiavi nel root creato da zero |
| `scripts/install-modules.sh` | `make modules_install` su log con `rc` e uscita 3 prima di proseguire | MIGLIORE POSSIBILE — F12: con `set -e` `MOD_RC=$?` e il messaggio sono irraggiungibili; l'abort comunque funziona |
| `scripts/install-rust.sh` | URL rustup per architettura, download `.sha256` e confronto sha256, PATH persistente chiarito | OK |
| `scripts/mk-arch-rootfs.sh` | guardia `mountpoint` su `$MNT` | DA CORREGGERE — F5: la guardia arriva dopo `rm`/`truncate`/`mkfs` di `$OUT` |
| `scripts/mk-mini-rootfs.sh` | guardia `mountpoint` su `$MNT` | DA CORREGGERE — F5: stessa posizione tardiva della guardia |
| `scripts/mkimage.sh` | rigenera initramfs; rifiuta `NAME=boot-umi.img` con `TOUCH!=fts521` | OK |
| `scripts/mkinitramfs.sh` | `find`/`cpio`/`gzip` separati con exit check, file temporanei, gate dimensione prima della promozione | OK |
| `scripts/multiid-dtb.sh` | sostituito il blocco Python vuoto con verifica `dtc` degli msm-id dopo il round-trip | MIGLIORE POSSIBILE — F13: nella pipeline `dtc`–`grep` l'exit di `dtc` non è controllato |
| `scripts/prepare-tree.sh` | allowlist su `DST` risolto con realpath, rifiuto target esistente non-git, sync wifi e `DTC_FLAGS ... -@` anche su alberi già presenti | OK |
| `scripts/set-console-path.sh` | corrette le promesse su simplefb/DRM | DA CORREGGERE — F4: la modalità che il commento descrive come fallback non supera la validazione di `build.sh` |
| `deploy/README.md` | nuova sezione battery/installazione, rimossi i volumi dallo script audio, rimandi UCM | DA CORREGGERE — F2, F15, F16: percorso sysfs errato ripetuto, soglie descritte male, esempi SSH col vecchio IP |
| `deploy/attendi_orologio.sh` | richiede `NTPSynchronized=yes`, logga il timeout | OK — resta da verificare sul campo il valore della proprietà e la scelta di uscire 0 al timeout |
| `deploy/install-audio-firmware.sh` | pre-check `adsp.b00`, salta i non-file, conta solo gli `install` riusciti | DA CORREGGERE — F8: `install && n=...` non fa uscire sotto `set -e`; l'errore resta ingoiato |
| `deploy/ssh-config.example` | `HostName umi.local` per `umi` e `umi-user` | DA CORREGGERE — F9: nel repo non esiste alcuna installazione/configurazione mDNS/Avahi |
| `deploy/umi-audio-init.service` | rimossi `DIGITAL_PCT`/`ANALOG_PCT` | OK |
| `deploy/umi-audio-init.sh` | fallisce su modprobe/card/route, indice card da `/proc/asound/cards`, rimossi i livelli | DA CORREGGERE — F1: la regex per l'indice non corrisponde all'id reale della scheda |
| `deploy/umi-charge-limit` | in banda HIGH..LOW mantiene lo stato OFF già assunto | DA CORREGGERE — F2: il percorso sysfs ha il trattino invece dell'underscore e il controllo `-r` esce 0 in silenzio |
| `deploy/umi-wifi-powersave.timer` | aggiunto `OnUnitActiveSec=120s` per ritentare | OK |
| `deploy/umi-wpa-late.service` | polling di `wpa_state=COMPLETED` per max 30 s al posto di `sleep 10` | MIGLIORE POSSIBILE — F10: al timeout il servizio fallisce e `dhcpcd` non viene più avviato; non c'è un nuovo tentativo |
| `docs/ARCH-ROOTFS.md` | rimosse le opzioni `--no-panic-test` inesistenti dagli esempi | OK |
| `docs/AUDIO.md` | rimossa la duplicazione; livelli ricondotti all'UCM come unica fonte | OK — resta da chiarire sul device il rischio over-temperature (vedi «Da verificare») |
| `docs/BATTERY.md` | aggiunto `usbin-plugin` all'elenco degli IRQ usati dal driver | OK sul fix IRQ; resta F17 sul nome sysfs |
| `docs/KDE.md` | soglia 200 e intervallo `[154, 709]` allineati a `panel-xiaomi-umi.c` | OK |
| `docs/RUNBOOK.md` | aggiornato il paragrafo sulle opzioni dell'initramfs | DA CORREGGERE — F18: la promessa del self-test automatico a 60 s resta, e l'elenco «solo» omette `--usb-console`/`--no-usb-console` |

## Finding residui

### ALTA

#### F1 — L'indice della scheda audio viene cercato nel campo sbagliato di `/proc/asound/cards`
- **Gravità**: ALTA
- **Dove**: `deploy/umi-audio-init.sh:93`
- **Scenario**: il driver `snd-soc-sm8250` registra l'id scheda `X10`; l'output registrato in `HANDOFF-AUDIO-2026-11-18.md:22,33` è `card 0: X10 [sm8250]: Xiaomi Mi 10` e nel formato `/proc/asound/cards` l'id sta tra `[...]`, mentre `sm8250` è il nome del driver. La nuova regex pretende `sm8250` **dentro** `\[[^]]*sm8250[^]]*\]`, quindi non produce output. `CARD` resta vuota e le righe 96–99 dicono «card present but its index is unreadable» e escono 1.
- **Effetto**: con il servizio reale (nessun `CARD=` nell'unità) `umi-audio-init` fallisce prima di `amixer`; la rotta `TERT_MI2S_RX ... MultiMedia1` non viene mai attivata e l'audio non parte. Prima `CARD=0` funzionava nel caso normale: è una regressione.
- **Fix minimo**: estrarre l'indice dalla riga che descrive il driver `sm8250` **dopo** `]:`, per esempio `sed -n 's/^[[:space:]]*\([0-9]\{1,\}\)[[:space:]]*\[[^]]*\]:[[:space:]]*sm8250[[:space:]]*-.*/\1/p'`, oppure usare `aplay -l`; mantenere la variabile `CARD` come override.

#### F2 — Il limitatore di carica scrive su un percorso sysfs inesistente e si dichiara riuscito
- **Gravità**: ALTA
- **Dove**: `deploy/umi-charge-limit:10` (e `deploy/umi-charge-limit:13`)
- **Scenario**: il driver incluso da questo repo dichiara `power_supply_desc.name = "pm8150b_charger"` (underscore) in `power/qcom_pm8150b_charger.c:739`; la directory di classe è quindi `/sys/class/power_supply/pm8150b_charger/charging_enabled`. Lo script costruisce `/sys/class/power_supply/pm8150b-charger/charging_enabled` (trattino). A ogni esecuzione `[ -r "$CHARGER" ]` è falso e la riga 13 esce **0**. Il timer non segnala errori.
- **Effetto**: la batteria non viene mai limitata a 80/70; il timer risulta riuscito ogni 60 s. Anche la nuova sezione di `deploy/README.md:85` documenta il nome sbagliato (e `docs/BATTERY.md:57` continua a dire `pm8150b-charger(或类似)`).
- **Fix minimo**: usare `pm8150b_charger/charging_enabled`, verificando il nome reale risolto da sysfs al primo test; non uscire 0 se manca il file (loggare e uscire non-zero, oppure usare un `ConditionPathExists` esplicito), e aggiornare i due documenti.

#### F3 — Togliere `--allow-untrusted` da un root appena creato fa fallire sempre `apk add`
- **Gravità**: ALTA
- **Dove**: `scripts/fetch-busybox.sh:16` (il root è azzerato a `scripts/fetch-busybox.sh:25`)
- **Scenario**: `rm -rf /tmp/armroot` e `mkdir -p /tmp/armroot` creano un root senza `/tmp/armroot/etc/apk/keys`. `apk add --root /tmp/armroot ...` cerca le chiavi configurate **dentro quel root**; nessuna chiave viene copiata e non si passa `--keys-dir`. La firma dell'indice del repository Alpine non può essere verificata: `fetch busybox-static` restituisce 1 anche con rete ok. Il fallback `fetch musl busybox` fallisce allo stesso modo, lo script esce 1 e `mkinitramfs.sh:40` si ferma. La rimozione di `--allow-untrusted` senza predisporre il trust è una regressione.
- **Effetto**: su una WSL senza `/tmp/armroot/bin/busybox.static` già presente non è più possibile rigenerare l'initramfs (e quindi `mkimage.sh`); con il binario già presente il solo `fetch-busybox.sh` fallisce comunque.
- **Fix minimo**: prima di `apk add`, copiare `/etc/apk/keys` nel nuovo root (`mkdir -p /tmp/armroot/etc/apk/keys && cp -a /etc/apk/keys/. /tmp/armroot/etc/apk/keys/`) oppure passare esplicitamente le chiavi host con l'opzione supportata (`--keys-dir`), mantenendo la verifica delle firme e il fail-fast. Va provato sul WSL `umi`; il procedimento presuppone che `/etc/apk/keys` esista sull'host Alpine, quindi va verificato anche quello.

#### F4 — La modalità `simplefb` non supera la validazione di `build.sh`
- **Gravità**: ALTA
- **Dove**: `scripts/set-console-path.sh:38` e `scripts/set-console-path.sh:57`; controllo che la rifiuta in `scripts/build.sh:379`
- **Scenario**: `sh scripts/set-console-path.sh simplefb` sostituisce `# CONFIG_FB_SIMPLE is not set` con `CONFIG_FB_SIMPLE=y`, spegne `DRM_SIMPLEDRM` e poi chiama `build.sh`. Dopo `olddefconfig`, il ciclo `for s in FB_SIMPLE RANDOMIZE_BASE WERROR; do check_n "$s"; done` trova `FB_SIMPLE=y`, imposta `fail=1` e `build.sh` esce 2. Lo stesso accade partendo da una configurazione già passata a `FB_SIMPLE=y`. Il commento aggiornato descrive `simplefb` come la via di ripiego disponibile (senza `drm_panic`), ma quel percorso non è compilabile.
- **Effetto**: il fallback documentato non arriva mai alla compilazione; l'unico modo è modificare a mano il gate di `build.sh`. Il fix documentale non ha chiuso il disallineamento.
- **Fix minimo**: rendere il controllo coerente con la mutua esclusione: con `DRM_SIMPLEDRM=y` pretendere `FB_SIMPLE` spento; con `FB_SIMPLE=y` pretendere `DRM_SIMPLEDRM` spento e non chiedere `FB_SIMPLE` spento. In alternativa togliere `FB_SIMPLE` dall'elenco dei `check_n` incondizionati e aggiungere il controllo dell'altro capo.

### MEDIA

#### F5 — Il controllo «già montato» delle rootfs arriva dopo aver distrutto l'immagine di output
- **Gravità**: MEDIA
- **Dove**: `scripts/mk-arch-rootfs.sh:51` (preceduto da `rm` a `:39`, `truncate` a `:41`, `mkfs` a `:46`); identico in `scripts/mk-mini-rootfs.sh:33` (dopo `rm` a `:25`, `truncate` a `:26`, `mkfs` a `:30`)
- **Scenario**: `KEEP_MOUNT=1 sh scripts/mk-arch-rootfs.sh <tar>` lascia `$MNT=/mnt/umirootfs` montato su `/root/arch/umi-rootfs.img`. Al secondo avvio, prima di raggiungere la nuova guardia, lo script cancella il file di backing (`rm -f "$OUT"`), lo ricrea con `truncate -s` vuoto e ci costruisce sopra un ext4; **poi** `mountpoint -q` vede il vecchio mount ancora attivo ed esce 1. Lo stesso vale per l'immagine mini.
- **Effetto**: l'immagine montata resta orfana (il loop device tiene l'inode cancellato) e le modifiche manuali fatte con `KEEP_MOUNT=1` sono perse allo smontaggio; `$OUT` è ora un'immagine vuota. La guardia evita il mount a stack, ma distrugge il proprio artefatto prima di controllare.
- **Fix minimo**: spostare `if mountpoint -q "$MNT"; then ... exit 1; fi` all'inizio dello script, prima di `rm`/`truncate`/`mkfs` di `$OUT` (idealmente prima di qualsiasi altra operazione). Alternativa: rifiutare se `$OUT` è il backing del mount, usando un controllo esplicito.

#### F6 — `REPO` è ancora calcolato con `lastword` e fallisce se il checkout contiene spazi; le variabili passate al comando WSL non sono quotate
- **Gravità**: MEDIA
- **Dove**: `Makefile:24` (calcolo `REPO`); `Makefile:22` (`ENV`) e `Makefile:64` (`--name $(NAME)`)
- **Scenario**: con il repo in `C:\dev\umi repo` oppure in `/tmp/a b`, `$(lastword $(MAKEFILE_LIST))` spezza il nome del makefile sullo spazio e `REPO` diventa un percorso troncato; `cd "$(REPO_WSL)/scripts"` porta nella directory sbagliata o fallisce. Lo stesso per `make build TREE='/root/my tree'`/`TC` con spazi: `TREE=... JOBS=... TC=...` viene inserito non quotato nella stringa `sh -c`, quindi il valore viene spezzato e la shell tenta di eseguire il secondo pezzo. Anche `NAME='my image'` in `make pack` viene spezzato.
- **Effetto**: i target `build`, `dtb`, `initramfs` e `pack` falliscono o usano un `TREE` diverso da quello voluto in checkout/path con spazi. Il commento a `Makefile:32-35` ammette il limite, ma non lo rifiuta né lo corregge: è una regressione rispetto al caso normale in cui `make` veniva eseguito dal root del repo.
- **Fix minimo**: usare `REPO := $(CURDIR)` (documentando `make -C`/esecuzione dalla root) invece di `lastword` su un percorso non quotabile, oppure fallire subito con un messaggio esplicito se `REPO` contiene spazi; quotare/validare `TREE`, `JOBS`, `TC` e `NAME` nella riga comando. Aggiungere un test con un path contenente uno spazio.

#### F7 — Il `sed` che rimuove i parametri `pstore_blk` è greedy e cancella il resto della CMDLINE
- **Gravità**: MEDIA
- **Dove**: `scripts/enable-pstore-blk.sh:32`
- **Scenario**: se `CONFIG_CMDLINE` contiene un parametro `pstore_blk.*` non in fondo, per esempio `CONFIG_CMDLINE="console=tty0 pstore_blk.blkdev=8:15 console=ttyMSM0,115200n8 loglevel=8"`, il pattern ` pstore_blk\.\(...\)=[^"]*` consuma tutto fino alle virgolette finali e cancella anche `console=ttyMSM0,115200n8 loglevel=8`. Il nuovo pattern allargato aumenta solo il numero di parametri che innescano lo stesso effetto; il vecchio codice aveva già il problema per `blkdev`.
- **Effetto**: la CMDLINE ricostruita perde console/loglevel/altri parametri; il kernel successivo può avviarsi senza console o con comportamento cambiato pur passando la build. Nel caso generato dallo script (tre parametri accodati) il test non si manifesta, ma la rimozione promette di ripulire configurazioni arbitrarie.
- **Fix minimo**: fermare il match a spazio o virgoletta, per esempio `s/ pstore_blk\.\(blkdev\|best_effort\|kmsg_size\)=[^ "]*//g`, poi verificare con una CMDLINE con altri parametri prima e dopo.

#### F8 — `install` può fallire a metà senza fermare lo script né cambiare esito
- **Gravità**: MEDIA
- **Dove**: `deploy/install-audio-firmware.sh:30`
- **Scenario**: disco pieno o errore I/O durante uno dei file `adsp.*`: `install -m 644 "$f" ... && n=$((n + 1))` è un AND-list; per POSIX `set -e` non si applica al comando prima di `&&`. Il primo `install` fallisce, `n` non viene incrementato ma il ciclo continua con i file successivi; dopo il ciclo il secondo ciclo (`[ -f ] && install`) e gli `echo`/`ls` finali rendono l'exit code 0. Resta un firmware parziale in `/lib/firmware/...` e il messaggio «installed N» (contatore dei soli successi, non errore).
- **Effetto**: firmware audio incompleto, `<n>` minore del numero atteso ma script «riuscito»; il prossimo boot carica un ADSP parziale. Inoltre un errore dopo il `mount -o ro` non esegue l'`umount` finale (nessun trap): il mount resta attivo.
- **Fix minimo**: `if ! install -m 644 "$f" "$FW/$(basename "$f")"; then echo "...">&2; exit 1; fi; n=$((n + 1))` (o `install ... || { ...; exit 1; }`) e installare un trap di umount prima di uscire; prevedere rollback o almeno un esito non-zero.

#### F9 — `umi.local` non è fornito da questo repo: gli alias SSH possono smettere di risolvere
- **Gravità**: MEDIA
- **Dove**: `deploy/ssh-config.example:8` (e `:24`)
- **Scenario**: la nuova configurazione sostituisce l'IP con `umi.local` e il commento dice «via avahi on both ends», ma nel repo non c'è nessun pacchetto, unità, configurazione `avahi`/`nss-mdns` o firewall per mDNS; il rootfs di `scripts/mk-arch-rootfs.sh:135` imposta solo `hostname umi`. Né il tarball Arch base né Windows garantiscono che `.local` risolva. Senza Avahi sul telefono (o senza mDNS sul client) `ssh umi` e `ssh umi-user` danno `Could not resolve hostname umi.local`.
- **Effetto**: gli alias appena modificati non funzionano più in un'installazione che non aggiunge esplicitamente Avahi su entrambi i lati; prima l'IP hardcoded almeno funzionava finché il lease restava quello.
- **Fix minimo**: usare un placeholder (`HostName <IP-WiFi>`) con istruzioni per DHCP reservation, oppure aggiungere al repo/deploy i passi di installazione e verifica di `avahi` + `nss-mdns` su entrambi gli host prima di proporre `umi.local`. Aggiornare anche gli esempi a `deploy/README.md:120-121`, che sono rimasti al vecchio IP.

#### F10 — Il polling WiFi di 30 s fallisce e non avvia più `dhcpcd`, senza un nuovo tentativo
- **Gravità**: MEDIA
- **Dove**: `deploy/umi-wpa-late.service:11`
- **Scenario**: l'associazione richiede più di 30 s (AP lento, DFS, scan/retry): il ciclo esce 1 dopo 30 iterazioni. Per `Type=oneshot` systemd non esegue l'`ExecStart` successivo (`systemctl start dhcpcd@wlan0.service` a `:12`), il servizio va in failed e `RemainAfterExit=yes` non impedisce il fallimento; `deploy/umi-wpa-late.timer` ha solo `OnBootSec=90s` e non ritenta. Prima il vecchio `sleep 10` lasciava comunque partire `dhcpcd`, che tipicamente può attendere il carrier e ottenere il lease quando l'associazione completa dopo.
- **Effetto**: il WiFi si associa tardi ma resta senza indirizzo finché non si avvia `dhcpcd` a mano; un errore transitorio di `wpa_cli`/supplicant all'avvio costa la connettività dell'intero boot. Il valore 30 s non è derivato da una misura; è ancora una scadenza fissa, solo più lunga.
- **Fix minimo**: aggiungere un nuovo tentativo del servizio (`Restart=on-failure` con `RestartSec` o timer ripetuto con `OnUnitActiveSec`), oppure un ciclo di attesa più lungo con un `ExecStartPost`/unità separata per `dhcpcd` che non venga saltata al timeout. Verificare sul device che il caso >30 s produca davvero un lease una volta ritentato.

#### F11 — `dtb-only.sh` salta silenziosamente un DTS mancante e compila quello vecchio nella kernel tree
- **Gravità**: MEDIA
- **Dove**: `scripts/dtb-only.sh:22`
- **Scenario**: se un file di `dts/` è stato rinominato/rimosso ma esiste ancora una copia vecchia in `$TREE/arch/arm64/boot/dts/qcom/`, `[ -f "$WS/dts/$f" ] && cp ...` restituisce falso, non copia e prosegue (è in un AND-list, `set -e` non l'aborta). Lo script compila l'originale e stampa `OK`.
- **Effetto**: si ottiene un DTB che non corrisponde alle sorgenti del repo, con exit 0; lo stesso tipo di problema che il nuovo controllo di `build.sh:66-68` chiude per il build completo. Per il caso normale i tre DTB ci sono, ma il percorso veloce resta in disaccordo.
- **Fix minimo**: copiare la stessa guardia di `build.sh`: `[ -f "$WS/dts/$f" ] || { echo "!! manca $WS/dts/$f"; exit 1; }`, poi `cp -f`.

### BASSA

#### F12 — In `install-modules.sh` il recupero di `rc` è irraggiungibile per via di `set -e`
- **Gravità**: BASSA
- **Dove**: `scripts/install-modules.sh:54` (poi `:55`; `set -e` a `:14`)
- **Scenario**: `make ... modules_install` è un comando semplice; se `make` ritorna non-zero, `set -e` termina subito la shell. Le righe `MOD_RC=$?`, `tail -5 "$MOD_LOG"` e il messaggio «modules_install 失败» non vengono eseguite, e il file temporaneo creato da `mktemp` non viene rimosso. Il trap di unmount per fortuna gira.
- **Effetto**: la build fallisce ancora (quindi il difetto originario del `| tail` è chiuso), ma l'operatore non vede le ultime righe del log né il messaggio previsto e resta un file in `/tmp`.
- **Fix minimo**: eseguire `make ... || MOD_RC=$?` con `MOD_RC=0` iniziale, oppure `if make ...; then MOD_RC=0; else MOD_RC=$?; fi`, e solo dopo `tail`/`rm`/`exit 3`.

#### F13 — La verifica `multiid-dtb` perde l'exit code di `dtc`
- **Gravità**: BASSA
- **Dove**: `scripts/multiid-dtb.sh:36`
- **Scenario**: `if ! dtc -I dtb -O dts "$DST" 2>/dev/null | grep -q 'msm-id = ...'`. `/bin/sh` non ha `pipefail`: se `dtc` scrive abbastanza output da contenere gli msm-id e poi fallisce (errore di formato/IO su un DTB corrotto), `grep` esce 0, la condizione non entra e lo script stampa «完成». Il `2>/dev/null` nasconde anche il motivo.
- **Effetto**: un DTB non ricostruibile può essere dichiarato valido; la verifica appena aggiunta copre solo il caso in cui `grep` non trova nulla.
- **Fix minimo**: catturare l'output in un file temporaneo solo dopo `dtc ... || { echo ...; exit 4; }`, poi fare `grep` sul file (o `set -o pipefail` in bash, non in `/bin/sh`).

#### F14 — `make help` non segue il nuovo percorso assoluto
- **Gravità**: BASSA
- **Dove**: `Makefile:51`
- **Scenario**: `make -f C:/dev/relay-demo/umi-mainline-arch/Makefile help` da un'altra cwd: `@sed -n '2,14p' Makefile` cerca `Makefile` nella cwd chiamante e fallisce, mentre gli altri target ora usano `$(REPO)`. Anche da WSL con `make -f /path/Makefile` succede lo stesso.
- **Effetto**: il target di aiuto resta l'unico non indipendente dalla cwd; il fix «absolute repo root» è incompleto.
- **Fix minimo**: usare `"$(REPO)/Makefile"` nel comando `sed` (dopo aver risolto F6 per i path con spazi).

#### F15 — Le soglie 80/70 nel README non corrispondono ai confronti del codice
- **Gravità**: BASSA
- **Dove**: `deploy/README.md:90`
- **Scenario**: la tabella dice «above HIGH (80 %) stops charging, below LOW (70 %) resumes it». Il codice a `deploy/umi-charge-limit:21-24` usa `-ge` e `-le`: a **80 %** spegne e a **70 %** riaccende. Seguendo il README, a batteria esattamente a 80 % ci si aspetterebbe ancora carica attiva e a 70 % ancora OFF.
- **Effetto**: la soglia documentata è spostata di un punto percentuale; non cambia il codice ma rende difficile giudicare il comportamento al bordo.
- **Fix minimo**: «at or above 80 %» / «at or below 70 %» oppure riportare esplicitamente `>=`/`<=`.

#### F16 — Gli esempi SSH del README contraddicono la nuova regola «never hardcode it»
- **Gravità**: BASSA
- **Dove**: `deploy/README.md:120`
- **Scenario**: dopo il passaggio di `ssh-config.example` a `umi.local`, le righe 120–121 illustrano ancora `ssh ... root@192.168.1.253` e `umi@192.168.1.253`; lo stesso IP non è più il valore configurato e il commento a `deploy/ssh-config.example:4-5` dice di non hardcodarlo. Un lease DHCP cambiato rende l'esempio non funzionante.
- **Effetto**: chi segue il README usa un indirizzo potenzialmente obsoleto; la documentazione non è stata aggiornata insieme all'esempio.
- **Fix minimo**: usare gli alias (`ssh umi`, `ssh umi-user`) o un placeholder `<IP-WiFi>` con la spiegazione DHCP/mDNS.

#### F17 — `docs/BATTERY.md` indica nomi sysfs che non corrispondono ai driver del repo
- **Gravità**: BASSA
- **Dove**: `docs/BATTERY.md:57`
- **Scenario**: il comando mostra «期望：battery / pm8150b-charger(或类似)», ma i descrittori sono `qcom-battery` (`power/qcom_fg.c:983`) e `pm8150b_charger` (`power/qcom_pm8150b_charger.c:739`). Chi cerca `battery` o `pm8150b-charger` con `ls /sys/class/power_supply/` non trova le voci attese. La nuova sezione battery di `deploy/README.md:85` riprende lo stesso nome con trattino.
- **Effetto**: verifica fuorviante del driver, e lo stesso errore che rende inattivo F2. È un errore documentale preesistente, non introdotto dall'aggiunta di `usbin-plugin` (che è infatti corretta).
- **Fix minimo**: riportare `qcom-battery` e `pm8150b_charger` (e aggiornare contemporaneamente `deploy/README.md:85`).

#### F18 — `docs/RUNBOOK.md` promette ancora il self-test automatico rimosso e omette due opzioni reali
- **Gravità**: BASSA
- **Dove**: `docs/RUNBOOK.md:220` (e l'elenco a `:228`)
- **Scenario**: le righe 220–221 dicono che l'initramfs «di default disegna da solo dopo 60 secondi» un QR di self-test. `initramfs/init:454-458` dice che quel self-test è stato rimosso; `mkinitramfs.sh` non ha alcuna opzione per riattivarlo e la nuova riga 228 lo riconosce solo per le opzioni, non per la promessa precedente. Inoltre la riga 228 elenca come «solo» quattro opzioni, ma lo script a `scripts/mkinitramfs.sh:27-28` supporta anche `--usb-console` e `--no-usb-console`.
- **Effetto**: l'operatore attende invano un QR automatico che non comparirà; l'elenco delle opzioni è incompleto. Il fix ha rimosso i flag inesistenti ma non il resto della procedura obsoleta.
- **Fix minimo**: cancellare le righe 220–221 o sostituirle con il test manuale via debugfs indicato a `initramfs/init:460-463`; a `:228` aggiungere `--usb-console`/`--no-usb-console`.

## Da verificare

- `deploy/attendi_orologio.sh:14-15`: sul campo `timedatectl show -p NTPSynchronized --value` restituisce `yes` con il `systemd-timesyncd` configurato? Se l'host usasse un client NTP diverso o la proprietà restasse `no`, ogni servizio TLS aspetterebbe 200 s. Il timeout continua a uscire 0 per scelta documentata: verificare che il solo log basti.
- `deploy/umi-wifi-powersave.timer:10-12`: comportamento reale di `OnUnitActiveSec` dopo un servizio `oneshot` fallito con `RemainAfterExit=yes` (versione systemd del WSL/telefono), e assenza di effetti collaterali del trigger ogni 120 s dopo il primo successo (dovrebbe essere un no-op). Serve `systemd-analyze verify`/prova sul device.
- `docs/AUDIO.md:133-137`: il testo dice che i valori 913/20 sono abbastanza alti da fare scattare l'over-temperature warning e, poco dopo, che questa unità usa proprio 913/20. Il fix ha scelto l'UCM max come unica fonte, ma non riduce il rischio termico: verificare se il warning sia accettato o se serva cambiarne i valori. Va anche verificato che il comportamento UCM/PulseAudio sia quello osservato sul device; il solo codice non lo decide.
- `deploy/umi-wpa-late.service:11`: tempo di associazione reale e comportamento di `wpa_cli -i wlan0 status` quando il socket del supplicant non è ancora pronto; il timeout di 30 s è arbitrario (vedi F10).
- `scripts/set-console-path.sh:18-24`: l'affermazione «mdss KMS non sottrae il cont-splash; fbcon usa fb_simple» dipende dall'ordine di probe/registrazione dei framebuffer nel kernel e dal comportamento dell'ABL: va provato sul device. Il blocco di build in F4 è invece certo dal codice.
- `scripts/prepare-tree.sh:31-35`: disponibilità e semantica di `realpath -m --` nella BusyBox/Alpine del WSL `umi`, e conversione `wslpath` di percorsi Windows con drive/backslash/UNC: non eseguite qui (WSL non accessibile). Il controllo di sicurezza è corretto nel caso normale, ma il test su WSL resta da fare.
- `scripts/fetch-busybox.sh:16`: la prova runtime di `apk add --root /tmp/armroot` sul WSL `umi` non è stata possibile in questa sessione (sandbox/accesso WSL negato); il codice di `apk-tools` carica le chiavi da `<root>/etc/apk/keys` e il root viene ricreato vuoto, quindi il fallimento è atteso, ma va confermato col messaggio effettivo del sistema.
- `scripts/install-rust.sh:42-60`: URL `.sha256` per tutte le architetture dichiarate e disponibilità di `sha256sum`/`od` sulla Alpine ospite non sono stati verificati eseguendo lo script; il checksum via HTTPS protegge dalla corruzione, non dalla compromissione del server che serve sia binario sia hash.
- Non verificati per vincolo di sessione: `bash -n` (sandbox), build reali, `systemd-analyze verify`, accesso a WSL o al telefono. Nessun risultato di runtime è quindi da considerare provato.
