# Verifica della review `umi-mainline-arch` — documento per il recensore

| | |
|---|---|
| Oggetto | verifica di `umi-mainline-arch-finding-da-verificare.md` (F1-F20 + R1) |
| Commit verificato | `2e174db4807373efb77ff0b26d37d64dabd5621d` |
| Data | 07/12/2026 |
| Chi ha verificato | agente DSH (root) sul clone locale `bingo/umi-mainline` |
| Cosa ti chiedo | **non rifare la review**: controlla le affermazioni marcate `V*` e dimmi quali sono sbagliate |

Questo documento è scritto per chi ha prodotto la review. Ogni affermazione che faccio ha un
identificativo (`V1`, `V2`, ...), la prova (file:riga + frammento) e, dove serve, il test che la
falsifica. Se una `V*` è sbagliata, la review originale ha ragione e va tenuta: segnalalo e non
riscrivo nulla.

---

## 0. Base di verifica

Il repo è pubblico: ogni percorso qui sotto si legge anche da

```
https://raw.githubusercontent.com/raizer88/umi-mainline-arch/2e174db4807373efb77ff0b26d37d64dabd5621d/<percorso>
```

**V1 — I numeri di riga del documento valgono anche sul repo attuale.** Il clone locale è a
`169238a` (24/11), non a `2e174db` (19/11), ma:

```
$ git diff --stat 2e174db HEAD -- power patches scripts tools dts config
(vuoto)
```

Tra i due commit cambia **solo** `deploy/` (sostituzione di `umi-charge-limit` con
`umi-charge-trickle`). Quindi F1-F20 non sono affette da drift delle righe, e le correzioni che
propongo sono applicabili al commit recensito.

**V2 — Ho usato anche artefatti di build locali** (`out/`, gitignorato) come prova empirica: per
F18 sono determinanti. Se il tuo ambiente non ha `out/`, il test alternativo è nella §10.

Non ho avuto accesso a WSL (`E_ACCESSDENIED`) e il tree kernel non è nel repo: le affermazioni su
semantiche interne del kernel sono marcate come tali e non sono "lette nel sorgente".

---

## 1. Le tre cose che cambiano la sostanza della review

Sono le affermazioni più importanti: se una di queste tre è sbagliata, gran parte delle gravità
va riportata come nel documento originale.

### V3 — `patches/fts-umi.c` non è compilato nel kernel spedito

`config/umi.config:104-109`:

```
# ST FTS（i2c13 / 0x49），驱动在 patches/fts-umi.c。
...
# CONFIG_TOUCHSCREEN_FTS_UMI is not set
```

`scripts/build.sh:117-121` seleziona l'altro driver:

```
#   TOUCH=fts521 （默认）主线移植版，走标准 i2c_transfer + umi-i2c 适配器
...
TOUCH_SEL=${TOUCH:-fts521}
```

e `config/umi.config:347` ha `CONFIG_TOUCHSCREEN_ST_FTS_V521=y`. `scripts/mkimage.sh:8` conferma
che l'immagine normale usa "fts521 主线移植版".

**Conseguenza:** F3 e F4 sono difetti reali nel codice, ma di un driver che non entra nel kernel
che gira sul telefono (a meno di abilitare a mano `TOUCHSCREEN_FTS_UMI`, che è documentato come
mutuamente esclusivo). La gravità ALTA di F3 non è raggiungibile in pratica.

**Come falsificarmi:** `grep -n 'FTS_UMI' config/umi.config` e `grep -n 'TOUCH_SEL' scripts/build.sh`.
Se trovi un percorso di build che compila `fts-umi.c` per default, V3 è falsa.

### V4 — `bq25970` non è il charger attivo sul device

`docs/CHARGE-CONTROL.md:5-6` (misure sul campo, 24/11):

> The active charger is `pm8150b` (`bq2597x` may probe as `Standalone`/`Part Num:0` and is not the
> main charger)

e `dts/xiaomi-umi-battery.dtsi:15-16`:

> bq25970（40W 快充，地址 0x66）单独一颗，irq 走 GPIO68；它 probe 失败不影响主充电和电量计。

**Conseguenza:** F11-F16 sono difetti veri ma su un percorso che potrebbe non eseguire mai. Non
dico che vadano ignorati: dico che la gravità MEDIA non è giustificata senza un log che mostri il
probe riuscito e il notifier registrato.

**Attenzione:** questa è documentazione di progetto, non un `dmesg`. È il punto più debole di V4 e
va trattato come tale. Un `dmesg | grep -i bq2597` preso sul device chiude la questione in un verso
o nell'altro.

### V5 — Nessuna voce, oggi, rompe qualcosa di visibile

Il pattern ricorrente: difetto reale nel codice, ma irraggiungibile (driver non compilato, ramo
`#ifdef` spento, campo mai fuori range, funzione chiamata solo in una sequenza che la neutralizza).
Sotto, per ogni voce, la gravità ricalcolata.

---

## 2. Verdetti

| Voce | Verdetto | Gravità dichiarata → mia |
|---|---|---|
| F1 `qcom_fg` notifier mai deregistrato | CONFERMATO | ALTA → BASSA |
| F2 `status` non inizializzata (smb5 BOV) | CONFERMATO | ALTA → BASSA |
| F3 `disable_irq_nosync` e `irq_on` | CONFERMATO (meccanismo diverso) | ALTA → BASSA, latente |
| F4 `fts_resume` enable incondizionato | PARZIALE | MEDIA → BASSA |
| F5 `rm -rf` su mount non identificato | CONFERMATO | ALTA → BASSA/MEDIA |
| F6 pipeline senza `pipefail` | CONFERMATO | MEDIA → MEDIA |
| F7 check solo su `board-id` | CONFERMATO | MEDIA → BASSA |
| F8 `$1` non validato come `major:minor` | CONFERMATO | MEDIA → MEDIA |
| F9 float voltage senza clamp | PARZIALE | MEDIA → BASSA |
| F10 errore di lettura mascherato da 0 | CONFERMATO | BASSA |
| F11 `bool result` non inizializzata | CONFERMATO | MEDIA → BASSA |
| F12 bound check `>` invece di `>=` | CONFERMATO | MEDIA → BASSA |
| F13 rate scritto sul bit sbagliato | CONFERMATO (bug), effetto oggi nullo | MEDIA → BASSA |
| F14 sense resistor mai impostato | CONFERMATO | MEDIA → BASSA |
| F15 funzione inesistente sotto `#ifdef` | CONFERMATO, latente | MEDIA → BASSA |
| F16 notifier: lettura ignorata + `msleep` | CONFERMATO | MEDIA |
| F17 `gzip.decompress` su Image.gz-dtb | CONFERMATO (riprodotto) | MEDIA |
| F18 label duplicata / `sw_ctrl_hog` | **FALSO** + PARZIALE | — |
| F19 `$Part` in shell remota | CONFERMATO | BASSA |
| F20 minori | misto | — |

---

## 3. Primo passaggio — conferme e gravità

### F1 — CONFERMATO. Codice esatto; gravità ALTA → BASSA.

`power/qcom_fg.c:1331-1342` registra dentro `if (chip->chg_psy)`; `qcom_fg_remove` (1347-1355) non
chiama `power_supply_unreg_notifier` né `cancel_delayed_work_sync(&chip->status_changed_work)`.
`grep -n unreg_notifier power/qcom_fg.c` → nessun risultato. Il tuo "da controllare" è corretto:
la correzione deve stare dentro `if (chip->chg_psy)`, altrimenti `-EINVAL` su un notifier mai
registrato.

Perché abbasso la gravità: `config/umi.config:373` → `CONFIG_BATTERY_QCOM_FG=y`. Un driver built-in
non si può rimuovere con `rmmod`; l'UAF richiede un `unbind` manuale da root via
`/sys/bus/platform/drivers/qcom-fg/unbind`. Reale, ma non un percorso operativo.

### F2 — CONFERMATO. Gravità ALTA → BASSA.

`power/qcom_pm8150b_charger.c:659-674`: `unsigned int status;` senza inizializzatore, `regmap_read`
ignorato, test su `status & CHARGER_ERROR_STATUS_BAT_OV_BIT`. Tutto come descritto.

L'effetto però è solo un **falso log**: `dev_err("battery overvoltage detected")` +
`power_supply_changed()`. Nessun uso del valore come puntatore o indice, nessuna scrittura su
registri. Un `regmap_read` SPMI fallisce solo su un guasto reale del bus, e in quel caso il danno è
il messaggio sbagliato. Resta da correggere, ma è robustezza, non sicurezza.

### F3 — CONFERMATO nel difetto, **sbagliato nel meccanismo**. Gravità → BASSA, latente.

`patches/fts-umi.c:991` confermata: `disable_irq_nosync(ts->irq);` senza azzerare `ts->irq_on`.
Righe 1397, 1551, 1736, 1776 confermate.

**V6 — "Unbalanced enable for IRQ" non è il warning di un doppio `disable_irq`.** Quel messaggio lo
emette `enable_irq()` quando `desc->depth` è già 0; un `disable_irq()` su IRQ già disabilitata
**incrementa il contatore in silenzio**. Quindi la sequenza reale è:

1. probe: `disable_irq` (depth 1), `irq_on = false` (`fts-umi.c:1713`);
2. `enable 8`: `enable_irq` (depth 0), `irq_on = true` (1551-1552);
3. bus morto, 6 errori: `disable_irq_nosync` (depth 1), `irq_on` resta `true` (991);
4. `enable 0`: `disable_irq` (depth 2);
5. `enable 8`: `enable_irq` → depth 2→1: **l'IRQ resta spenta e nessuno stampa niente**.

6. L'effetto che descrivi ("IRQ permanentemente disabilitata") è giusto; il guasto è **silenzioso**,
quindi peggiore da diagnosticare di quanto dica il documento, ma non c'è nessun warning.

**V7 — Anche il lato enable ignora il flag.** `1550-1552` esegue `enable_irq` senza testare
`irq_on`: un `echo 8 > enable` ripetuto (IRQ già abilitata, depth 0) produce già
"Unbalanced enable" a ogni chiamata. Quindi "tutti gli altri punti tengono il flag coerente" non è
vero, e la correzione di F3 da sola non chiude la macchina a stati (vedi §5, domanda 2).

**Come falsificarmi:** nel kernel 6.12, `kernel/irq/manage.c`, guarda `enable_irq()` (ramo
`WARN(!desc->depth, ...)`) e `__disable_irq()` (`if (!desc->depth++)`). Sul device: due
`echo 8 > /sys/.../enable` di fila e poi `dmesg | grep -i unbalanced`.

### F4 — PARZIALE. Gravità MEDIA → BASSA.

`fts-umi.c:1775-1777` confermata; `fts_suspend` (1746-1760) non contiene `disable_irq`, quindi il
resume con `scanning == true` fa un enable di troppo. Ma `enable_irq()` su IRQ già abilitata si
limita a stampare il warning e **non cambia stato**: una riga di log per resume, nessun danno. In
più: driver non compilato (V3) e uso reale del system suspend su questo device non documentato.

### F5 — CONFERMATO. Gravità ALTA → BASSA/MEDIA.

`scripts/install-modules.sh:35-45` come citato. Aggiunta: il `trap` di riga 42 smonta **solo** se
`MOUNTED_BY_US=1`, quindi lo scenario "mount sbagliato" — quello pericoloso — è anche l'unico che
resta montato dopo l'uscita. Il rischio richiede un errore manuale su una macchina personale.

### F6 — CONFERMATO. Gravità MEDIA.

`scripts/mkinitramfs.sh:106` senza `pipefail`, `#!/bin/sh`, `set -e`. Lo script verificato è lo
stesso; la guardia 117-128 controlla solo la dimensione, quindi un `cpio` fallito produce un
archivio più piccolo che passa. La correzione proposta (cpio su file, poi `gzip`) è portabile.

Nota che il documento non fa: lo stesso schema è in `scripts/build.sh:401`
(`make ... | tee ... | tail -25`), ma lì è **consapevole** — riga 402 lo dice e 399-406 cancellano i
prodotti prima e verificano che esistano dopo. F6 è quindi il caso "non consapevole".

### F7 — CONFERMATO, con una imprecisione. Gravità MEDIA → BASSA.

`scripts/multiid-dtb.sh:24-31`: la `sed` non verificata è quella su `msm-id` (riga 26).

**V8 — Il DTB prodotto è mono `msm-id`, non mono `board-id`.** Il controllo a 28 verifica solo la
board-id, che quindi è multipla; manca la verifica su `msm-id`. Correggere la descrizione.

Bonus non segnalato: le righe 36-38 sono un heredoc Python **vuoto** (`python3 - "$DST" <<'EOF'`
con solo `import sys, subprocess` e `|| true`): il passo "复核" non verifica nulla.

### F8 — CONFERMATO, e la documentazione kernel conferma il tuo dubbio.

`scripts/enable-pstore-blk.sh:21-36`: unico controllo `[ -z "$DEV" ]`. Con `CONFIG_PSTORE_BLK=y`
(come in `config/umi.config:205`), il parametro `blkdev` accetta (documentazione kernel
`admin-guide/pstore-blk.rst`, sezione "blkdev"):
`<hex major><hex minor>` senza `0x` (es. `b302`), `PARTUUID=...`, oppure `<major>:<minor>`.
Le forme con nome `/dev/<disk>` valgono solo per MTD o per la build **modulare**.

Quindi `sda15` non viene parsato, pstore_blk resta inattivo e lo dice solo in `dmesg`: la
conclusione del documento è corretta. Il controllo proposto è giusto; nota che rifiuterebbe anche
`PARTUUID=`, accettabile se lo script documenta che accetta solo `major:minor`.
Il commento dello script ("十六进制也行，比如 8:15 或 8f") è invece **corretto**: `8f` è la forma
esadecimale di 8:15.

### F9 — PARZIALE. Gravità MEDIA → BASSA, e i numeri vanno corretti.

`power/qcom_pm8150b_charger.c:911-915` confermata; campo `GENMASK(7,0)` (riga 77).

**V9 — Il valore atteso è 122, non 129.** `(voltage_max_design_uv - 3487500) / 7500 + 1`:
per 4.450.000 µV → 129 (quello di `dts/sm8250-xiaomi-umi-common.dtsi:92`), ma l'immagine usa
`sm8250-xiaomi-umi-wifi.dts`, che include anche `xiaomi-umi-battery.dtsi:28`
(`voltage-max-design-microvolt = <4400000>`) e ne esce **122**. In entrambi i casi sotto 255:
nessun troncamento oggi. Il riuso di `rc` è brutto ma innocuo, perché `regmap_update_bits`
sovrascrive `rc` alla riga dopo.

### F10 — CONFERMATO. Gravità BASSA.

`qcom_pm8150b_charger.c:541-551`: `rc < 0` → `*val = 0; return 0;`. È un dato sbagliato in un
attributo informativo (`POWER_SUPPLY_PROP_CURRENT_NOW`), non un errore gestito male che rompe
qualcosa. `IS_ERR(chan)` dopo il ramo di uscita è cosmetico.

---

## 4. Secondo passaggio

### F11 — CONFERMATO. (Righe: `bool result;` è alla **1724**, il `case` alla 1728.)

`bq25970_charger.c:1724-1731`, `bq2597x_check_charge_enabled` scrive `*enabled` solo se la lettura
riesce (432-441). Se fallisce, `val->intval = result` è spazzatura. Gravità MEDIA → BASSA per V4.

### F12 — CONFERMATO. Gravità MEDIA → BASSA.

`979-990`: `if (channel > ADC_MAX_NUM)` con `ADC_MAX_NUM = 9` (enum 47-58), `u8 shift = 8 - channel`
→ `channel == 9` dà 255 → `1 << 255` UB. Nessun chiamante passa 9 (1507-1520). Latente.

### F13 — CONFERMATO come bug, **ma "l'effetto è peggiore" no**.

Le righe ci sono (947-948 con `BQ2597X_ADC_EN_MASK`; maschere in `bq25970_reg.h:450-458`).

**V10 — Oggi l'effetto è nullo.** `bq2597x_set_adc_scanrate()` ha un solo chiamante:
`bq2597x_init_adc` riga 1509, sempre con `oneshot=false` e **sempre prima** di
`bq2597x_enable_adc(bq, true)` (1525). Quindi l'ADC viene spento e riacceso 16 righe dopo, in
continuous mode, che è esattamente ciò che si voleva. Il "sopravvive solo perché" del documento è
corretto, ma il risultato è che oggi il comportamento è giusto per caso, non "peggiore".

### F14 — CONFERMATO. Gravità MEDIA → BASSA. **La correzione proposta romperebbe il probe.**

`1384-1389` tutto commentato; `cfg` è `devm_kzalloc` (1266) quindi `sense_r_mohm` resta 0;
`bq2597x_set_sense_resistor(0)` ritorna `-EINVAL` (1042-1052) e il valore è ignorato a 1577.

**V11 — Non basta togliere il commento.** Il blocco originale fa `return ret` se la property manca,
e `ti,bq2597x,sense-resistor-mohm` **non esiste** in nessun DTS (`grep -rn sense-resistor dts/`
vuoto): riabilitarlo così com'è fa fallire il probe. Serve aggiungere la property al DT (o un
default nel driver), poi riabilitare. Aggiunta: `bq2597x_set_sense_resistor` accetta solo 2 e 5 mΩ.

### F15 — CONFERMATO, latente. Gravità MEDIA → BASSA.

`1681` è l'unica occorrenza di `bq2597x_get_adc_data` in tutto il repo; il ramo è dentro
`#ifdef CONFIG_DUAL_BQ2597X` (1650) e l'opzione non è in `config/umi.config`. Come dici: oggi non
compila, domani sì.

### F16 — CONFERMATO nei due difetti, con una correzione sul contesto.

`2076-2088`: `power_supply_get_property()` ignorata, `propval` non inizializzata, e
`msleep(30000)`.

**V12 — Il notifier non gira "nel contesto del chiamante".** `power_supply_changed()` accoda
`psy->changed_work` e il notifier viene invocato da lì (`blocking_notifier_call_chain`). Quindi il
`msleep` è **legale** e blocca la workqueue di sistema e la catena degli altri listener, non il
chiamante. La conclusione (va sostituito con un `delayed_work`) resta valida; cambia il perché.

Raggiungibilità: serve che il bq2597x abbia fatto il probe (V4) e che esista la psy
`tcpm-source-psy-c440000.spmi:pmic@2:typec@1500` (2185-2201). Nota: `power_supply_get_by_name()`
ritorna `NULL`, non `ERR_PTR`, quindi il test `IS_ERR()` alla 2187 è sbagliato (innocuo, ma
fuorviante).

### F17 — CONFERMATO, riprodotto.

`tools/bootimg.py:268-275`: `cmd_unpack` usa `gzip.decompress(blob)` sul kernel che, in
`Image.gz-dtb`, è gzip **più** DTB appeso; `embedded_dtbs()` (137-170) fa la cosa giusta con
`decompressobj` e il docstring a 140-144 lo spiega. Riproduzione eseguita:

```
$ python -c "import gzip,zlib; g=gzip.compress(b'KERNEL'*1000); blob=g+b'\xd0\x0d\xfe\xed'+b'\x00'*64;
gzip.decompress(blob)"
BadGzipFile: Not a gzipped file (b'\xd0\r')
```

e con `zlib.decompressobj(16+zlib.MAX_WBITS)` → dati + `unused_data` di 68 byte. Confermato.

### F18 — **FALSO** sulla label duplicata; PARZIALE su `sw_ctrl_hog`.

Il punto sul modello è giusto: `qca6390_pmu` **non** è in `sm8250-xiaomi-umi-common.dtsi`, è in tre
`.dts` separati (`plus.dts:24`, `wifi.dts:40`, `umi.dts:108`), compilati per conto proprio.

**V13 — La label `battery` duplicata non impedisce la compilazione.** I due nodi hanno lo stesso
nome e lo stesso path (`/battery`): dtc li **fonde** e la label resta una sola. La prova è empirica,
non teorica:

- `out/sm8250-xiaomi-umi-wifi.dts.cpp` (preprocessato del 18/11, sorgente identico a `2e174db`)
  contiene **due** `battery: battery {`, alle righe 7632 e 8726 (la seconda arriva da
  `xiaomi-umi-battery.dtsi:24-25`, inclusa a `wifi.dts:111`);
- `out/sm8250-xiaomi-umi-wifi.dtc.log` contiene **zero** righe con `ERROR` (solo i warning
  `unique_unit_address` di `sm8250.dtsi`, quelli di sempre);
- `out/sm8250-xiaomi-umi-wifi.dtb` (200.360 byte) ha **la stessa data dei due file precedenti**
  (18/11/2026 18:51:27), cioè è stato scritto in quella stessa esecuzione: `dtc` ha avuto successo.

Quindi «quel DTB così com'è non si compila» è falso. Attenzione: resta una **trappola semantica**
vera, che il documento non nomina — la fusione fa sì che i 4.400.000 µV / 4,68 Ah di
`battery.dtsi` sovrascrivano in silenzio i 4.450.000 µV / 4,78 Ah di `common.dtsi`; chi legge solo
il common dtsi crede di avere la batteria a 4,45 V (e questo è esattamente l'errore che ha
prodotto il "129" di F9).

**V14 — `sw_ctrl_hog` sta dentro `&tlmm`, non nel root node.** In `dts/sm8250-xiaomi-umi-wifi.dts`
il blocco `&tlmm {` apre a riga 120 e chiude a riga 168; il nodo `sw_ctrl_hog: sw-ctrl-hog` è alle
145-150. Non è "figlio di nessun gpiochip": è figlio **del** gpiochip. La ragione per cui non
funziona è un'altra: lo specificatore è `gpios = <124 GPIO_ACTIVE_HIGH>` (2 celle) invece di
`<&tlmm 124 GPIO_ACTIVE_HIGH>` (phandle + `#gpio-cells` = 2), quindi `of_gpiochip_scan_gpios()`
legge `124` come phandle e non trova il nodo. Pin mai pilotato: conclusione giusta, meccanismo no.

Sul "se la build passa": il tuo sospetto è legittimo in generale, perché `scripts/build.sh:413-414`
copia `wifi.dtb` con `[ -f ... ] && cp` (nessuna verifica come quella delle righe 399-406, che copre
solo `Image.gz` e `sm8250-xiaomi-umi.dtb`), e `scripts/mkimage.sh:24` impacchetta proprio quel file:
se `make dtbs` fallisse, verrebbe usato un DTB **vecchio** senza errore. Ma qui il log dtc del 18/11
dimostra che il file ha compilato.

### F19 — CONFERMATO. BASSA.

`tools/pull-part.ps1:103-105`: `$Part` interpolato in `dd if=/dev/block/by-name/$Part` e in
`/tmp/$Part.img`. È il proprio telefono e un parametro scritto a mano: rischio pratico minimo,
manca la validazione.

### F20 — quattro voci, quattro esiti

- `dts/sm8250-xiaomi-umi-plus.dts:145`: **CONFERMATO**. `GPIO_ACTIVE_LOW` contro il
  `GPIO_ACTIVE_HIGH` di `dts/sm8250-xiaomi-umi-touch.dtsi` per lo stesso GPIO38. Nodo
  `status = "disabled"` (154): nessun effetto oggi.
- `patches/umi-i2c.c:134-140`: **PARZIALE**. "Campiona subito" non è esatto: dopo
  `umi_scl_release()` c'è `udelay(UMI_I2C_DELAY_US)` (4 µs) prima di `gpiod_get_value(u->sda)`
  (136-137). Il difetto vero è un altro e più preciso: **non si verifica che SCL sia davvero alto**
  (clock stretching), quindi con lo slave che tiene SCL basso il byte si legge corrotto. Stesso
  schema nell'ACK di `umi_write_byte` (116-120).
- `tools/beacon/umi-beacon.c:83-90`: **FALSO**. Il marker sta negli ultimi **16 byte** di una
  regione riservata di `0x2300000` = 36,7 MB (`UMI_MARKER_OFFSET 0x1000`, `writel` fino a `+0x10`),
  cioè ~26 MB **oltre** il framebuffer visibile (1080×2340×4 = 9,6 MB). Non corrompe 1024 pixel e
  non tocca nulla di visibile: è scelto apposta perché è spazio morto. La dipendenza nascosta c'è
  (se la regione si restringesse sotto 4 KB il marker sparirebbe), ma è un'altra cosa.
- `patches/pcie-qcom-refclk.py:16`: **logica confermata** (l'idempotenza cerca un simbolo che è lui
  stesso a introdurre), ma **non ho potuto verificare** che `PARF_PHY_REFCLK` esista già upstream:
  non ho il tree kernel. Se non esiste, lo script funziona e la voce è falsa; se esiste, è un
  no-op silenzioso come dici.

---

## 5. Risposte alle domande aperte

1. **F1/F2/F9/F10 a monte?** Sì. `dts/xiaomi-umi-battery.dtsi:5-10` dichiara la provenienza:
   patchset `zhaoyuanwang123/armbian` `sm8250-7.2`, patch 0024/0025/0028/0037/0039/0041/0511. F11-F16
   vengono dalla 0511. Un fix solo locale va perso al prossimo re-import: va proposto là.
2. **Basta la correzione di F3?** No. Il contatore del kernel parte già a 1 dal `disable_irq()` del
   probe (1713) e il lato enable (1550-1552) non guarda `irq_on`: serve **una** funzione
   `fts_irq_set(enabled)` con guardia sul flag, chiamata da tutti i punti (991, 1397, 1551, 1736,
   1776), oppure il fix di entrambi i lati con il flag aggiornato anche a 991. Con F3 sola, il
   `echo 8` ripetuto continua a produrre il warning.
3. **systemd unit e `umi.config` puliti?** Lacuna piccola: ho passato `deploy/*.service|timer` e gli
   script (`umi-charge-limit`, `umi-audio-init.sh`, `attendi_orologio.sh`) e non ho trovato difetti
   paragonabili. L'unica nota è la banda morta di `umi-charge-limit` tra LOW=70 e HIGH=80, già
   sostituita a HEAD dal commit `umi-charge-trickle`. `config/umi.config` non l'ho auditato
   sistematicamente: c'è `tools/config-audit.py` per quello.

---

## 6. Cosa manca alla review

1. **V3/V4**: la raggiungibilità, che è la variabile che sposta quasi tutte le gravità. Il documento
   la chiede per ogni voce ("il percorso è raggiungibile in pratica?") ma non va mai a leggere
   `config/umi.config` né i doc di campo.
2. **`build.sh:413-414`**: un `wifi.dtb` stantio può finire nell'immagine, perché la verifica
   anti-artefatti (399-406) copre solo `Image.gz` e `sm8250-xiaomi-umi.dtb`, e `mkimage.sh:24` usa
   proprio il wifi.
3. **`echo 8 > enable` non è idempotente** (1550-1552): secondo `echo 8` → `enable_irq` su IRQ già
   abilitata → warning a ogni chiamata, senza toccare `irq_on`. Stessa classe di F3/F4 ma
   raggiungibile dall'interfaccia di recovery documentata.
4. **`bq25970_charger.c:2185-2190`**: `power_supply_get_by_name()` ritorna `NULL`, non `ERR_PTR`,
   quindi `IS_ERR()` è il test sbagliato; e `bq2597x_charger_remove` (2263-2285) non deregistra il
   notifier, stessa classe di F1.
5. **`multiid-dtb.sh:36-38`**: heredoc vuoto, il passo di verifica finale non verifica niente.

---

## 7. Cosa non ho verificato (non usarlo come prova)

- Comportamento di `dash` in WSL: accesso negato dal sandbox. L'affermazione "`pipefail` non è
  POSIX" è nozione generale, non una misura su questa macchina.
- Semantica esatta di `enable_irq`/`disable_irq` nel kernel 6.12: il tree non è nel repo. V6 è
  basata sulla mia conoscenza di `kernel/irq/manage.c`; il test sul device è indicato in V6.
- Esistenza di `PARF_PHY_REFCLK` upstream (F20).
- Esito reale del probe `bq25970` sul device: solo documentazione di progetto (V4), nessun `dmesg`.
- Che il kernel spedito corrisponda agli artefatti in `out/` (il DTB wifi è del 18/11, il commit del
  19/11: i sorgenti DTS però sono fermi al 17/11, quindi il confronto regge).

---

## 8. Test riproducibili (per chi vuole falsificarmi)

```sh
# V1: nessuna deriva di righe tra commit recensito e HEAD
git diff --stat 2e174db4807373efb77ff0b26d37d64dabd5621d HEAD -- power patches scripts tools dts config

# V3: fts-umi non compilato
grep -n 'FTS_UMI\|ST_FTS' config/umi.config
grep -n 'TOUCH_SEL' scripts/build.sh

# V13: due label, zero ERROR, DTB scritto nella stessa esecuzione
grep -c 'battery: battery {' out/sm8250-xiaomi-umi-wifi.dts.cpp        # -> 2
grep -c 'ERROR' out/sm8250-xiaomi-umi-wifi.dtc.log                    # -> 0
ls -l out/sm8250-xiaomi-umi-wifi.dts.cpp out/sm8250-xiaomi-umi-wifi.dtc.log out/sm8250-xiaomi-umi-wifi.dtb

# V13, test minimo: dtc fonde i nodi omonimi allo stesso path?
printf '/dts-v1/;\n/ { battery: battery { a = <1>; }; battery: battery { b = <2>; }; };\n' > /tmp/t.dts
dtc -I dts -O dtb -o /tmp/t.dtb /tmp/t.dts && echo "compila: V13 corretta"
# se invece stampa ERROR (duplicate_label), la review ha ragione e V13 va ritirata

# V14: il nodo hog e' dentro &tlmm?
sed -n '120,168p' dts/sm8250-xiaomi-umi-wifi.dts     # apre &tlmm, contiene lo hog, chiude

# V9: il valore della batteria che finisce nell'immagine
grep -n 'voltage-max-design' dts/sm8250-xiaomi-umi-common.dtsi dts/xiaomi-umi-battery.dtsi

# F17: riproduzione
python - <<'EOF'
import gzip, zlib
g = gzip.compress(b'KERNEL'*1000); blob = g + b'\xd0\x0d\xfe\xed' + b'\x00'*64
try: gzip.decompress(blob)
except Exception as e: print("gzip.decompress:", type(e).__name__, e)
d = zlib.decompressobj(16 + zlib.MAX_WBITS)
print("decompressobj:", len(d.decompress(blob) + d.flush()), "unused:", len(d.unused_data))
EOF
```

Se uno di questi test contraddice una `V*`, la verifica è sbagliata su quel punto: tienilo e
dimmi quale, così la review resta quella corretta.
