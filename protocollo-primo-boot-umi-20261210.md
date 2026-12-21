# Protocollo di primo boot — kernel mainline su Xiaomi Mi 10 (`umi`) — PARTE 1: pre-volo e comandi

> Per Raizer, da eseguire da solo su Windows PowerShell. Regola madre: si usa solo `fastboot boot`
> (carica in RAM, **non scrive partizioni**). Mai `fastboot flash boot`, mai `erase`, mai toccare
> `dtbo` / `vendor_boot`.
> Riferimenti `docs/…:riga` verificati sul clone; dove la documentazione cita file che **non esistono
> nel repo** lo dico esplicitamente. Complemento: PARTE 2 (triage per sintomo e ritorno).

---

## 0. Cosa può davvero vedere un `fastboot boot`

Prima dei comandi, un fatto che cambia l'aspettativa: con `fastboot boot` si caricano **kernel +
initramfs**, e basta. Il telefono eseguirà solo ciò che è **compilato dentro**:

| Sottosistema | Config | Lo vedi al primo boot? |
|---|---|---|
| Charger bq25970 (le fix su batteria e ricarica) | `CONFIG_CHARGER_BQ25970=y` (`config/umi.config:375`) | **Sì** |
| Pannello Xiaomi (soglia, clock, backlight) | `CONFIG_DRM_PANEL_XIAOMI_UMI=y` (`:101`) | **Sì** |
| DRM/MSM + DSI | `CONFIG_DRM_MSM=y` … `_DSI_7NM_PHY=y` (`:93-97`) | **Sì** |
| Touch FTS | `# CONFIG_TOUCHSCREEN_FTS_UMI is not set` (`:109`) — acceso solo via `EXTRA_CONFIG` | **Sì, se il build ha passato `EXTRA_CONFIG`** |
| Audio (CS35L41 ×2, WCD938x, ADSP) | `=m` (`:386-388`) | **No**: moduli, servono nel rootfs |
| WiFi, UFS, rootfs completo | moduli / rootfs | **No** |

Conseguenza pratica: il primo boot collauda **charger, pannello e touch**. Se l'audio non si sente non
è un difetto delle fix: i moduli non sono stati caricati. E se il touch non risponde, la prima verifica
non è nel driver ma nel comando di build (vedi §8).

---

## 1. Pre-volo (10 minuti)

Non si boota un'immagine di cui non si conosce l'hash. Nella cartella del repo:

```powershell
Get-FileHash .\out\boot-umi-test.img -Algorithm SHA256 | Format-List
Get-FileHash .\out\Image.gz            -Algorithm SHA256 | Format-List
```

`boot-umi-test.img` deve essere **16.334.848 byte**, sha256 `b978356c…`. Se non torna, **fermati**: stai
per testare un'immagine diversa da quella che credi — ed è esattamente il tipo di errore che il difetto
088 di `pack-umi.py` rendeva possibile (immagine che ha fallito l'autocheck e resta su disco, pronta
da flashare).

| Controllo | Comando | Se fallisce |
|---|---|---|
| Il telefono è in fastboot e risponde | `fastboot devices` | cavo **dati** (non solo ricarica), driver USB, telefono in bootloader: `adb reboot bootloader`, o spento + **Volume− e Power** |
| Bootloader sbloccato | il seriale deve comparire; `fastboot boot` non deve dire `not allowed` | senza sblocco non si carica nulla: fermarsi |
| Batteria sufficiente | — | sotto il **40%** la carica finisce a metà test: ricaricare prima |
| Immagine coerente | i due `Get-FileHash` | rigenerare l'immagine, non bootarla |

---

## 2. Il passo da due minuti che ne risparmia due giorni

Prima di testare la **nostra** immagine, se hai il backup dell'`boot.img` **originale**:

```powershell
fastboot boot C:\umi-backup\boot-originale.img
```

Cosa fa: carica il kernel del produttore, senza scrivere niente. Non è un test del nostro codice, è un
test **dell'ambiente**. Se neanche quello parte, il problema non è nel kernel mainline ma in cavo,
driver, ABL o procedura — e ogni minuto speso a leggere log sarebbe sprecato. `docs/RUNBOOK.md:6-8` lo
chiama «第 0 步» (passo zero), ed è la ragione per cui lo metto davanti a tutto.

> Igiene documentale: `RUNBOOK.md:6` rimanda la matrice completa a `docs/RISK-AUDIT-2.md` e
> `RUNBOOK.md:106` a `docs/LOG-EXTRACTION.md`. **Nessuno dei due file è nel repo** (verificato:
> `git ls-files` non li conosce). La matrice «autorevole» non esiste: questa parte la sostituisce, e i
> due riferimenti vanno o ricreati o tolti.

---

## 3. A0 — prima di tutto, gli occhi che non sono lo schermo

```powershell
powershell -ExecutionPolicy Bypass -File tools\watch-usb.ps1
```

Cosa fa, in parole povere: resta in ascolto sull'USB e appena compare il gadget **`1D6B:0104`** stampa
un timestamp e apre da solo la seriale salvando la console in `out\usb-console.log`
(`docs/RUNBOOK.md:88-104`). Sul telefono non scrive niente. **Avvialo prima** del boot, non dopo.

Perché è il passo più importante: `1D6B:0104` significa «kernel + initramfs + userspace partiti».
Separa definitivamente «il kernel non parte» da «il kernel parte e non vedo niente»: senza questa
distinzione uno schermo nero è un'informazione inutilizzabile.

L'initramfs espone **due** funzioni USB insieme:

- **CDC-ACM** (seriale, quella che il watcher cattura): shell interattiva;
- **una chiavetta** che compare come unità su Windows con dentro `dmesg.txt`, `pstore.txt`,
  `partitions.txt`: nessun driver seriale, nessun PuTTY. È la strada più economica per portare via i log.

---

## 4. A1 — il cronometro (dice a che livello si è rotto)

Con `fastboot boot` avviato, misura i secondi dal comando al ritorno in fastboot
(`docs/RUNBOOK.md:108-116`):

| Tempo | Cosa significa | Cosa fare |
|---|---|---|
| **< 5 s** | ha rifiutato l'**ABL**: formato immagine o DTB che non combacia | non è un driver da riprovare uguale: rigenerare immagine/DTB (`scripts/multiid-dtb.sh`) e ricontrollare l'output di `pack-umi.py` |
| **> 8 s** | il kernel è **partito** e poi è morto o si è piantato | pstore del boot morto (§7) e beacon (§7) |
| **non torna mai**, resta nero | il kernel è **vivo e piantato** (il watchdog `QCOM_WDT` continua a alimentare il cane) | pstore + beacon; spegnere con Power 10 s |

---

## 5. B — il boot vero, e cosa aspettarsi

```powershell
fastboot boot out\boot-umi-test.img
```

Sequenza attesa, nell'ordine:

1. il logo sparisce e compare **testo di kernel** (se il pannello si inizializza);
2. alla fine il banner dell'initramfs — `#  UMI MAINLINE BRING-UP INITRAMFS`: «siamo arrivati qui = il
   kernel gira, il console è pilotato, il userspace è partito» (`docs/RUNBOOK.md:139-155`);
3. dal PC il gadget `1D6B:0104` compare e la chiavetta si monta.

Tabella da tenere a portata (adattata da `docs/RUNBOOK.md:246-262`):

| Cosa vedi | Significato | Passo |
|---|---|---|
| nero, ritorno in fastboot **<5 s** | ABL ha rifiutato | ricontrollare `dtb_size`/`board-id`, provare i DTB multipli |
| nero, ritorno in fastboot **>8 s** | kernel partito, poi morto | pstore del giro prima |
| nero, **non torna** | kernel piantato | pstore + beacon |
| **compare `1D6B:0104`** | kernel **e** userspace vivi: manca solo lo schermo | prendere i log dalla chiavetta, poi curare il display |
| testo di kernel che scorre | ok | guardare **dove si ferma**: quell'ultimo driver è il sospetto |
| schermo a strisce o tagliato in diagonale | `stride` o formato del framebuffer sbagliato | `stride` in `dts/sm8250-xiaomi-umi-common.dtsi` (provare 4320 / 4352 / 4096) |
| acceso ma tutto bianco o tutto nero | backlight/pannello non pilotati | è lavoro sul pannello, non un errore di boot |

> Differenza rispetto a come è scritta la guida: `config/umi.config:93` ha **`CONFIG_DRM_MSM=y`**
> insieme a `DRM_SIMPLEDRM=y` (`:65`). Con mdss attivo il console passa dalla emulazione fbdev di DRM,
> non da simpledrm: se il **pannello** non fa probe non c'è framebuffer, quindi **niente testo** anche
> con il kernel perfettamente vivo. È il motivo per cui il watcher USB viene prima dello schermo.

---

## 6. A2 — decidere se credere allo schermo (opzionale, decisivo)

Separa «il kernel non disegna» da «lo schermo non funziona»: un programma aarch64 di 84 byte che tinge
di rosso e verde il framebuffer lasciato dall'ABL (`0x9c000000`), in ciclo
(`docs/RUNBOOK.md:118-137`).

```powershell
python tools\fbtest.py
python tools\pack-umi.py --kernel out\fbtest.bin --name fbtest --no-initramfs
fastboot boot out\boot-umi-fbtest.img
```

| Cosa vedi | Conclusione |
|---|---|
| rosso/verde alternati | l'ABL accetta l'immagine **e** la via dello schermo funziona: ogni debug sullo schermo è valido |
| nero e nessun gadget USB | l'ABL ha rifiutato, oppure spegne il pannello prima di cedere il controllo: resta solo USB/pstore |

Il valore: **decide se vale la pena aspettare testo sullo schermo**. Se neanche il test nudo disegna, il
fbcon non c'entra e si va di seriale e pstore.

---

## 7. Raccogliere le prove (in ordine di costo)

1. **La chiavetta** che l'initramfs espone: `dmesg.txt`, `pstore.txt`, `partitions.txt`. Zero software.
2. **La seriale** già catturata dal watcher in `out\usb-console.log`. Se la USB non enumera:
   `dmesg | grep -i dwc3` (`docs/RUNBOOK.md:176-184`).
3. **pstore**: il kernel scrive le sue ultime parole in ramoops a `0xb0000000` (4 MB). Basta
   **ribootare una volta** la nostra immagine e l'initramfs stampa da solo
   `==== [2] pstore / ramoops: last boot's dying words ====` (`docs/RUNBOOK.md:160-172`,
   `docs/RECOVERY.md:79-81`). È l'unico modo di vedere il crash senza UART.
4. **Il beacon**, quando è nero *e* non c'è USB:

   ```powershell
   wsl -d umi -u root -- sh <repo>/scripts/add-beacon.sh
   python tools\pack-umi.py --kernel out\Image-beacon.gz --name beacon
   fastboot boot out\boot-umi-beacon.img
   ```

   Il colore dice fin dove è arrivato il kernel (`docs/RUNBOOK.md:190-215`):

   | colore | almeno fino a |
   |---|---|
   | nero | prima di `postcore_initcall` (o ABL ha spento il pannello) |
   | blu | `postcore_initcall` |
   | ciano | `arch_initcall` |
   | verde | `subsys_initcall` |
   | giallo | `fs_initcall` |
   | console bianca su nero | dopo `device_initcall`: simpledrm o DRM sono saliti |

   Da togliere dopo: `scripts/remove-beacon.sh`.
5. **Il QR di panic**: `CONFIG_DRM_PANIC=y` con `PANIC_SCREEN="qr_code"` (`config/umi.config:122-138`)
   disegna il log compresso in un QR, da decodificare con
   `python tools\decode-panic-qr.py "<stringa>"` (`docs/RUNBOOK.md:217-244`). L'initramfs lo disegna
   **da solo dopo 60 secondi** come autotest: è anche il modo per verificare che il telefono sappia
   disegnare qualcosa.
   Da confermare in questa build: il percorso `qr_code` richiede `rustc`/`bindgen` in compilazione,
   altrimenti si spegne **in silenzio** e resta solo la console. Se il QR non compare non è un guasto:
   è una dipendenza di build mancante.

---

## 8. Due trappole di *questa* build

- **Touch**: `config/umi.config:109` ha `# CONFIG_TOUCHSCREEN_FTS_UMI is not set`. Il driver entra solo
  se il build passa `EXTRA_CONFIG` con `CONFIG_TOUCHSCREEN_FTS_UMI=y`. Se il touch non risponde, la
  prima domanda **non è nel driver**: è se è stato compilato. Verifica in `out/config-effective`.
- **Le fix dell'audio non si vedono**: CS35L41 e soci sono `=m`. Senza rootfs con i moduli installati il
  primo boot non li tocca: un eventuale «audio muto» in questa fase non dice niente sul codice.

---

## 9. Checklist da spuntare

```
[ ] 1. Batteria del telefono >= 40%
[ ] 2. `fastboot devices` elenca il seriale (cavo dati, non solo ricarica)
[ ] 3. Get-FileHash di boot-umi-test.img combacia (16.334.848 byte, b978356c…)
[ ] 4. (se disponibile) boot dell'immagine ORIGINALE riuscito = ambiente sano
[ ] 5. watch-usb.ps1 avviato e in ascolto PRIMA del boot
[ ] 6. Cronometro pronto
[ ] 7. fastboot boot out\boot-umi-test.img
[ ] 8. Secondi al ritorno in fastboot: ______ s   (<5 / 5-8 / >8 / non torna)
[ ] 9. Gadget 1D6B:0104 comparso?   SI / NO
[ ] 10. Se nero e senza USB: beacon lanciato, colore visto: ________
[ ] 11. Prove prese: chiavetta / usb-console.log / pstore   (cerchiare cosa si ha)
[ ] 12. Se serve: secondo boot per far riversare il pstore del crash
[ ] 13. Ritorno a LineageOS verificato (PARTE 2, §2)
```

Regola che vale più di tutte: **un `fastboot boot` per sessione di bootloader**. Il secondo, senza
`fastboot reboot-bootloader` in mezzo, dà `Failed to load/authenticate boot image` e produce un «boot
loop» che non è un boot loop.
---

# PARTE 2 — Triage per sintomo e ritorno a LineageOS

> Kernel avviato con `fastboot boot` (RAM, nessuna partizione scritta). Se qualcosa va storto, questa parte dice come riconoscerlo, come tornare a LineageOS e cosa riportare. Regola valida per tutta la parte: un `fastboot boot` per sessione di bootloader; mai `fastboot flash`, mai `erase`, mai toccare `dtbo`/`vendor_boot` — se un sintomo suggerisce di scrivere qualcosa, fermati e chiedi.

Avvio rapido del giro di prova (PowerShell, prima di `fastboot boot`): lancia il watcher USB, così anche a schermo nero sai se il kernel è arrivato allo userspace — `powershell -ExecutionPolicy Bypass -File tools\watch-usb.ps1` (`docs/RUNBOOK.md:88-95`). Gadget atteso `1D6B:0104`; se compare, il kernel + initramfs + userspace sono passati e il problema è solo lo schermo (`docs/RUNBOOK.md:91-103`). Nota: un report segnala PID vecchi negli script (`0104` vs `0105`) — `DA CONFERMARE` quale PID usa questa build: chiarisce `fastboot boot` seguito da Gestione dispositivi Windows / `out\usb-console.log` (`docs/FIELD-REPORT.md:127-133`).

Misura sempre il tempo dal comando `fastboot boot` al ritorno in fastboot: <5 s = rifiuto ABL (formato/DTB), >8 s = kernel partito poi morto/watchdog (`docs/RECOVERY.md:76-81`, `docs/RUNBOOK.md:108-116`).

## 1. Triage per sintomo → causa probabile → cosa fare → prova da raccogliere

Una riga per sintomo. "Prova" = la riga di log/comando esatta da salvare prima di spegnere (se hai shell/USB console; altrimenti vale il cronometro + cosa si vede a schermo).

| Sintomo | Causa probabile | Cosa fare | Prova da raccogliere |
|---|---|---|---|
| Schermo nero, telefono acceso, non torna in fastboot | Kernel partito e appeso (watchdog `QCOM_WDT` poi fermo) oppure console mai salita; anche DTB invalido in `cpu_relax` infinito (`docs/DIAGNOSIS.md:92-93`, `docs/RUNBOOK.md:157-158`) | Non insistere a schermo: guarda se il PC enumerato il gadget USB (watcher). Se sì hai la console seriale USB anche senza schermo. Se no, esci con Power 10 s (vedi §2) e al giro dopo leggi il pstore del boot morto | Cronometro; `out\usb-console.log` del watcher; al boot rescue: `/sys/fs/pstore/console-ramoops-0` (`docs/RUNBOOK.md:160-171`). `DA CONFERMARE` se questa build disegna il beacon: comando/build che abilita lo step F (`docs/RUNBOOK.md:191-199`) |
| Schermo nero, torna in fastboot in <5 s | ABL ha rifiutato l'immagine: DTB/matching/compressione (`docs/RECOVERY.md:76-78`) | Fermati: non è un problema di driver da ritentare uguale. Segnala e fai rigenerare l'immagine (board-id/msm-id, magic gzip) | Secondi esatti; nome file `.img` esatto; output PowerShell di `fastboot boot …` |
| Schermo nero, torna in fastboot dopo >8 s o riavvia da solo | Kernel avviato, poi panic/hang e reset watchdog (`docs/RECOVERY.md:79-81`, `docs/RUNBOOK.md:239-240`) | Esci/resetta, poi ribootta una volta sola (dopo §2, nuova sessione bootloader) per far riversare il pstore del crash sulla console successiva | Pstore del boot precedente: rescue `--root none` o `/sys/fs/pstore` al boot successivo riuscito (`docs/RECOVERY.md:79-81`); ultime righe viste a schermo |
| Schermo acceso (logo/cont-splash resta) ma nessuna console/testo | Si è fermato prima che `simpledrm`+fbcon disegnino su `tty0`, oppure pannello acceso senza immagine valida; `console=ttyMSM0` da sola non esce su cavo (`docs/RUNBOOK.md:264`, `docs/DIAGNOSIS.md:110`) | Non aspettare oltre ~30 s: controlla il watcher USB. Se il gadget c'è, la console è quella USB, non lo schermo; annota l'ultima riga/colore visto | Watcher/`usb-console.log`; foto/nota dell'ultimo testo o colore a schermo; `dmesg \| grep -i dwc3` se la USB non enumera (`docs/RUNBOOK.md:176-184`) |
| Schermo acceso, console ferma a metà e non va avanti | Boot appeso su un driver/servizio a metà initramfs/systemd; su cavo solo-caricatore la boot si pianta dopo WiFi/`8021q` sulla getty seriale (`docs/RECOVERY.md:106-110`) | Collega lo **stesso cavo a un PC** (host USB vero): nei casi documentati così la boot finisce (`docs/RECOVERY.md:108-110`) | Ultima riga a schermo + ora; se hai shell: `systemctl status serial-getty@ttyGS0` — `DA CONFERMARE` se il fix (`disable --now`) è già in questa build |
| Boot loop (logo/fastboot/riavvio si ripetono) | `fastboot boot` usato due volte nella stessa sessione bootloader (`Failed to load/authenticate boot image`), oppure kernel che resetta in loop (`docs/RECOVERY.md:37-38`) | Interrompi il loop con Power 10 s. Prima di **qualsiasi** ritentativo: `fastboot reboot-bootloader`, poi un solo `fastboot boot` | Quante volte hai lanciato `fastboot boot` in quella sessione; testi esatti a schermo/PC a ogni giro |
| Logo che resta e basta (niente fastboot, niente console, niente USB) | Kernel fermo molto presto, prima di console/USB; possibile hang initcall precoce (`docs/RUNBOOK.md:191-194`) | Power 10 s per uscire; al giro dopo usa il pstore (boot rescue `--root none`) invece di ritentare alla cieca | Cronometro fino a Power 10 s; pstore `console-ramoops-0` del boot morto (`docs/RUNBOOK.md:160-171`) |
| Touch morto (schermo ok, tocchi ignorati) | FTS non inizializzato o rimasto in suspend: la maschera `panel_init_done`/soft-reset di `fts-umi.c` (rischio build odierno) può far inizializzare il touch una volta sola o mai; in passato un blank lasciava IRQ+sensing spenti per sempre (`docs/TOUCH.md:1137-1138`) | Spegni/riaccendi lo schermo una volta e riprova (se è il caso suspend-entry, il primo tocco dopo può dirlo). Se hai shell, fai i controlli prova qui a lato prima di spegnere | `dmesg \| grep -i -e fts -e fb:` e stringa esatta `panel_init_done`/soft-reset/errori — `DA CONFERMARE` stringa in questa build: chiarisce il grep con `fts` senza filtro; conteggio IRQ prima/dopo 10 tocchi: `grep fts /proc/interrupts` (`docs/TOUCH.md:1103-1104`) |
| Touch funziona, poi muore dopo blank/lock schermo | Driver rimasto in suspend dopo `FB_BLANK_POWERDOWN` senza mai ricevere l'unblank (`docs/TOUCH.md:1137-1148`) | Riaccendi lo schermo; se torna, annota "morto dopo blank, vivo dopo power-cycle schermo" e non spegnere subito | Stesso conteggio IRQ prima/dopo blank scriptato o manuale (`docs/TOUCH.md:1153-1157`) |
| Schermo si corrompe dopo blank/idle con bande/rumore, si sistema spegni/riaccendi | Glitch DSI timeout+FIFO su blank/resume: l'host non resetta il link, solo off/on ripete la sequenza del pannello (`docs/FIELD-REPORT.md:46`, `docs/FIELD-REPORT.md:152-155`) | Spegni e riaccendi lo schermo **una** volta: se l'immagine torna normale, è questo caso, non un pannello morto | `dmesg \| grep -i -e dsi_err -e panel-xiaomi`: cerca `dsi_err_worker: status=5` (`docs/FIELD-REPORT.md:152-153`) |
| Schermo nero dal primo giro, o gamma/refresh visibilmente sbagliati (rischio `panel-xiaomi-umi.c`) | Soglia `width_mm` / check `clockrate` rimosso (rischio build odierno): pannello rifiutato, non acceso o modo sbagliato; distinto dal caso ABL <5 s perché il kernel qui è partito | Non ritentare varianti a caso: se USB/console c'è, raccogli le righe pannello qui a lato e segnala. Se lo schermo resta nero ma USB viva, il telefono è sano: usa la console USB | `dmesg \| grep -i panel-xiaomi`: riga modo (`1080x2340@60` atteso su questa unità Samsung, `docs/FIELD-REPORT.md:23`) — `DA CONFERMARE` stringhe `width_mm`/`clockrate` in questa build: chiarisce grep `panel` senza filtro; variante pannello effettiva (Samsung `…38_0c_0a` vs CSOT `…42_02_0b`, `docs/FIELD-REPORT.md:23`, `docs/FIELD-REPORT.md:29-31`) |
| Nessuna rete WiFi (icona spenta o `wlan0` assente) | Probe/associazione: avvio precoce `wpa_supplicant`/`iwd` è documentato come rottura (scan-abort ath11k → hang); il workaround è timer 90 s + BSSID/frequenza fissi; icona Plasma "off" può essere solo cosmetica a link già su (`docs/FIELD-REPORT.md:50-52`, `docs/FIELD-REPORT.md:149-150`) | Aspetta ≥90 s dal boot prima di dichiarare "wifi morto". Verifica coi comandi veri, non con l'icona | Shell: `ip link`, `dmesg \| grep -i -e ath11k -e wlan`, esito `wpa_cli status`/`ping` — `DA CONFERMARE` se `wpa_supplicant` è già in ritardo di 90 s in questa build: chiarisce `systemctl list-timers` |
| Nessuna rete ma WiFi risulta associato | Rete USB/RNDIS vs WiFi confuse, oppure hang da cavo solo-caricatore dopo associazione WiFi (`docs/RECOVERY.md:108-110`) | Prova entrando dal PC (host USB): se compare shell/SSH via `usb0`, la rete USB c'è e il problema è solo la getty/boot appesa | `ip addr` lato telefono; lato PC: se vedi gadget + porta COM (`docs/RUNBOOK.md:91-95`) |
| Nessuna batteria / niente ricarica, `bq2597x` assente in dmesg | `bq25970_charger.c` ora propaga gli errori: probe in `-EPROBE_DEFER` o fallito (rischio build odierno). Attenzione: nei documenti un suo probe fallito **non** spegne il charger principale né il fuel-gauge (`docs/BATTERY.md:73-75`), quindi "solo fast-charge assente" ≠ "nessuna batteria" | Se lo schermo mostra carica/% e il telefono resta acceso, è solo il ramo rapido BQ25970: segnala. Se manca proprio `battery` in `/sys/class/power_supply/`, è un guasto più a monte: raccogli le righe qui a lato e spegni | `dmesg \| grep -i -e bq25970 -e pm8150b -e smb5 -e qcom_fg` (codice errore stringa esatta) (`docs/BATTERY.md:54`); `ls /sys/class/power_supply/` atteso `battery` + charger (`docs/BATTERY.md:57`); `cat /sys/class/power_supply/*/capacity,status,online` (`docs/BATTERY.md:60-66`) |
| Telefono si spegne da solo dopo poco | Più cause documentate: hang/panic UFS sotto carico WiFi (link-dead → `hung_task` panic, `docs/FIELD-REPORT.md:89-100`), hang ath11k (`docs/FIELD-REPORT.md:103-107`), oppure clamp I2C `-EINVAL` nuovo (vedi riga sensori). `DA CONFERMARE` quale: lo dice il pstore, non l'oroscopo | Lascia finire lo spegnimento, non riavviare subito in loop: prima Power10s→fastboot→boot rescue per leggere il pstore del boot morto | Secondi di vita; cosa stavi facendo (WiFi on?); pstore precedente (`docs/RECOVERY.md:79-81`) |
| Sensori spariti / I2C rifiuta trasferimenti, `-EINVAL` in dmesg | Clamp `RECV_LEN` di `umi-i2c.c` ora torna `-EINVAL` (rischio build odierno): trasferimenti lunghi rigettati, device a valle non probano | Non è un brick: raccogli quali device mancano e le righe errore, poi esci con §2 | `dmesg \| grep -i -e i2c -e EINVAL -e umi-i2c` (stringa esatta `DA CONFERMARE`); `i2cdetect` sul bus interessato — es. touch FTS `i2c-3 @0x49` (`docs/FIELD-REPORT.md:24`), ampli audio `i2c3 @0x40/0x42` (`docs/AUDIO.md:52-53`), BQ25970 `i2c15 @0x66` (`docs/BATTERY.md:43-44`) |
| Audio assente (né speaker né auricolare) | Più probabili in ordine: (1) routing ALSA mai acceso → `hw_params -EINVAL`; (2) race boot ADSP: card mai creata; (3) firmware ADSP/`.jsn` mancanti; (4) stack sbagliato (PipeWire = crackle documentato, PulseAudio = pulito) (`docs/AUDIO.md:4-5`, `docs/AUDIO.md:116-123`) | Se hai shell e la card esiste, prova solo la verifica qui a lato, non reinstallare stack al volo | `dmesg \| grep -iE 'adsp\|PDM\|apr\|cs35l41\|sm8250-sndcard'` (`docs/AUDIO.md:153-155`); `aplay -l`; `cat /sys/class/remoteproc/*/state` (ADSP deve dire `running`) (`docs/AUDIO.md:161-169`) |

Legenda d'urgenza: se compaiono gadget USB + shell seriale, il kernel è vivo anche se lo schermo è nero — raccogli la prova da lì, poi esci con §2. Se non compare nulla e lo schermo resta nero, cronometra, esci con §2 e lascia parlare il pstore al giro dopo.

## 2. Ritorno a LineageOS (senza scrivere nulla)

Principio: `fastboot boot` carica il kernel in RAM e non scrive partizioni; un ciclo di alimentazione riporta ad Android (`docs/RECOVERY.md:4-5`, `docs/RUNBOOK.md:253`). Tutti i ritorni qui sotto sono quindi solo spegnimento/riavvio/comandi `fastboot reboot*` in lettura — niente `flash`, niente `erase`, niente `-w`.

### Caso A — il telefono torna da solo in fastboot o si riavvia
1. Lascia che finisca da solo (ABL lo restituisce al menu fastboot, `docs/DIAGNOSIS.md:72-79`). Non rilanciare `fastboot boot` nella stessa sessione.
2. Da PowerShell: `fastboot devices` (devi vedere il seriale). Poi `fastboot reboot` → il telefono si riavvia sulla `boot` di partizione (LineageOS intatta, se non è mai stata scritta).
3. Verifica (§2.4): deve comparire l'avvio Android normale, non il menu fastboot né un logo fermo.

### Caso B — kernel vivo con schermo/console o shell USB
1. Se hai una shell (seriale USB o console a schermo): prova prima il tasto **Power tenuto premuto 10 secondi** finché il telefono si spegne/vibra — è il metodo documentato per forzare l'uscita da uno stato piantato (`docs/RUNBOOK.md:255`). Non serve PowerShell.
2. Da spento: rientra in fastboot solo se devi ritentare/raccogliere prove: telefono spento, tieni **Volume Giù + Power** (`docs/RECOVERY.md:32`).
3. Per ritentare dopo un `fastboot boot` fallito nella stessa sessione: `fastboot reboot-bootloader` **prima**, poi un solo nuovo `fastboot boot` (`docs/RECOVERY.md:37-38`). Il kernel deve essere compresso (gzip/`ARM64` a offset 56, `docs/RECOVERY.md:37-38`) — se il secondo boot dà `Failed to load/authenticate boot image`, è quasi sempre la sessione singola, non un nuovo bug.

### Caso C — `fastboot` non risponde più sul PC, o il telefono non si spegne
1. **Power tenuto premuto 10 s** per forzare lo spegnimento, poi premi la combinazione per rientrare (`docs/RUNBOOK.md:255`).
2. Da fermo/spento: **Volume Giù + Power** → schermata fastboot (`docs/RECOVERY.md:32`; anche `adb reboot bootloader` se Android fosse vivo e con adb, `docs/RUNBOOK.md:269`).
3. Collega il telefono **al PC con cavo dati** (host USB reale), non al solo caricatore: su cavo charger-only la boot si è vista piantarsi dopo WiFi/`8021q`, e collegarla al PC l'ha fatta finire (`docs/RECOVERY.md:108-110`).
4. In PowerShell: `fastboot devices`. Se risponde → Caso A (`fastboot reboot`). Se è vuoto → cambia porta USB del PC e riprova `fastboot devices`; se resta vuoto, **fermati**: non flashare niente, annota cosa mostra lo schermo e segnala (§4). `DA CONFERMARE`: se questa unità con Power 10 s da kernel piantato (non da fastboot) spegne sempre — comando di controllo: cronometrare e annotare se vibra/si spegne entro ~10 s.

### Caso D — dopo il riavvio non parte Android ma parte Arch/loop
Fermati e non "aggiustare" da solo. È documentato che con `userdata` Arch, Android non parte senza ripristino/format di `userdata` (`docs/RECOVERY.md:34-35`, `docs/RECOVERY.md:61-62`). La procedura di ripristino storica prevede scritture e cancellazioni (`fastboot flash boot …` stock + format/`-w`, `docs/RECOVERY.md:64-68`) — **vietate in questo protocollo di primo boot**: tieni il telefono in fastboot, non lanciare `-w`, non formattare, e chiedi a chi ha scritto il codice (§4). In un primo boot puro via `fastboot boot` questo caso non dovrebbe capitare: se capita, è esso stesso una prova da riportare (dimostra che una partizione è stata scritta fuori protocollo).

### 2.4 Come verifichi di essere tornato a LineageOS
- Lo schermo supera il logo e mostra home/lockscreen Android responsive (non menu fastboot, non console kernel nera, non logo fermo).
- Su Windows il telefono non è più in fastboot: `fastboot devices` da PowerShell non deve più elencarlo come device fastboot finché resta in Android — `DA CONFERMARE` se su questa Lineage build `adb devices` risponde senza sblocchi: chiarisce `adb devices` a boot Android completato.
- Controllo extra anti-ambiguita: il watcher USB non deve più vedere il gadget mainline `1D6B:0104` (`docs/RUNBOOK.md:91-95`). Se Android è su e il gadget compare ancora, annotalo: è un'informazione utile, non un errore tuo.

## 3. Cosa NON fare (e perché peggiora le cose)

- **`fastboot flash boot …` / qualsiasi `flash`**: scrive la partizione `boot` in modo persistente; la via di fuga "spengo e torno a Lineage" smette di esistere. Documentato: si flasha solo con backup stock in mano (`docs/RUNBOOK.md:254`). Vietato in primo boot: fermati e chiedi.
- **Toccare `dtbo` (flash/erase)**: overlay del bootloader; le indagini WiFi lo hanno escluso come causa, ma resta una partizione persistente da non scrivere (`docs/RECOVERY.md:14-16`, `docs/WIFI.md:320-332`). Un `dtbo` sbagliato può cambiare il DT visto da ABL fuori dal tuo controllo.
- **`vendor_boot`**: su questo Mi 10 A-only **non esiste** (`docs/RECOVERY.md:27-28`); qualsiasi comando che la nomini è sbagliato per costruzione — non crearla, non flasharla, segnalalo.
- **`fastboot erase …` / `fastboot -w` / format `userdata`**: cancellano dati e l'installazione esistente. Il ripristino LineageOS storico li prevede solo fuori da questo protocollo (`docs/RECOVERY.md:64-68`; vedi Caso D sopra). Un `-w` al volo distrugge la prova e i dati senza risolvere il sintomo.
- **Formattare o "riparare" da TWRP la rootfs Arch**: TWRP qui non monta quel ext4 (`Invalid argument` per feature più nuove) — usarlo per formattare perde i dati senza sistemare la boot (`docs/RECOVERY.md:41-46`, `docs/FIELD-REPORT.md:119-124`).
- **Scrivere `boot` con `dd` in TWRP/adb**: in repo è la via per l'installazione persistente (`docs/RECOVERY.md:48-55`); in primo boot è esattamente la scrittura vietata. No.
- **Secondo `fastboot boot` nella stessa sessione bootloader senza `fastboot reboot-bootloader`**: fallisce con `Failed to load/authenticate boot image` e confonde la diagnosi (`docs/RECOVERY.md:37-38`).
- **Abilitare `iwd`/avvio precoce `wpa_supplicant` per "far prendere la rete"**: documentato come rottura (scan-abort ath11k → hang di sistema); il working path è ritardato/pinnato (`docs/FIELD-REPORT.md:50-51`, `docs/FIELD-REPORT.md:103-107`).
- **Provare a schermo per ore su cavo solo-caricatore**: può piantare la boot sulla getty seriale; attacca il PC (`docs/RECOVERY.md:106-115`).
- **Abbassare a mano tensioni/regolatori pannello** per inseguire gamma/refresh: il driver pannello ha il vincolo hard di non impostare tensioni (solo enable/disable bulk, valori dal DT/ABL) — `DA CONFERMARE` riga doc esatta in questa build; non improvvisare valori (`docs/DISPLAY.md:60-75` §3, sezione driver design).

## 4. Cosa riportare a chi ha scritto il codice

Invia questo minimo — senza questi punti il giro dopo non è utile. Una riga per voce, valori esatti (nomi file, secondi, stringhe d'errore): non parafrasare le righe di log.

1. **Sintomo + cronometro**: cosa hai visto (tabella §1) e i secondi da `fastboot boot` all'evento (rientro fastboot / ultimo testo / spegnimento). Soglie utili già in doc: <5 s vs >8 s (`docs/RECOVERY.md:76-81`).
2. **Schermo**: ultima riga visibile, presenza del banner initramfs (`UMI MAINLINE BRING-UP INITRAMFS...` = kernel+console+userspace già su, `docs/RUNBOOK.md:145-152`), eventuale logo fermo o bande dopo blank.
3. **USB watcher**: hai lanciato `tools\watch-usb.ps1` prima del boot? Il gadget `1D6B:0104` è comparso? A che secondo? Allega `out\usb-console.log` (`docs/RUNBOOK.md:88-103`). Se è comparso il drive USB: allege `dmesg.txt` / `pstore.txt` / `partitions.txt` (`docs/RUNBOOK.md:103`).
4. **Dmesg/pstore**: se hai shell, `dmesg | tail -n 100` più i grep del sintomo in §1 (touch `fts`, pannello `panel-xiaomi-umi`, batteria `bq25970/pm8150b`, rete `ath11k/wlan`, audio `adsp/cs35l41`, I2C `-EINVAL`). Se schermo nero/loop: pstore del boot morto letto al boot rescue (`--root none`) o al boot riuscito successivo, file `/sys/fs/pstore/console-ramoops-0` (`docs/RECOVERY.md:79-81`, `docs/RUNBOOK.md:160-171`).
5. **Contesto di boot**: cavo = PC host oppure solo-caricatore (`docs/RECOVERY.md:108-110`); batteria/% e collegata o no alla partenza (rileva per `online` in `docs/BATTERY.md:66`); cosa stavi facendo quando è morto (attesa boot, tocco, blank schermo, WiFi).
6. **Cosa è cambiato dall'ultimo boot funzionante**: nome esatto del `.img` avviato e, se sai, commit build (`DA CONFERMARE` campo commit atteso: chiarisce `git -C <repo> rev-parse --short HEAD` sulla macchina di build); stessa immagine che prima funzionava o immagine nuova? Elenca solo le variabili cambiate (una alla volta, `docs/RUNBOOK.md:83`).
7. **Esito §2**: da quale caso (A/B/C/D) sei uscito, quanti secondi ci ha messo Power 10 s, e verifica 2.4superata o no.
8. **Non includere**: passphrase WiFi, chiavi SSH, seriali, BSSID — restano sul PC proprietario (`docs/RECOVERY.md:98-101`, `docs/FIELD-REPORT.md:12`).

### Formato messaggio (copia e riempi)

```text
img: <nome esatto .img>
sintomo: <riga §1> | cronometro: <N s a evento>
schermo: ultima riga vista: <testo/colore/logo>
watcher usb: lanciato si/no | gadget 1D6B:0104 comparso: si/no a <N s> | log allegato: out\usb-console.log
cavo: PC host / solo-caricatore | batteria a inizio: <%>
dmesg/pstore: <ultime righe o file console-ramoops-0 allegato>
grep sintomo: <righe esatte copiate>
ultimo boot funzionante: <img>
cambiato da allora: <elenco variabili>
ritorno §2: caso <A/B/C/D>, Power10s ok si/no, verifica Lineage superata si/no
```

Se un punto non è raccoglibile (es. nessuna shell, schermo nero totale), scrivi `DA CONFERMARE` accanto alla voce e quale comando lo chiarirebbe al giro dopo — non inventare la causa.
