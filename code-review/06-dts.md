# 06 — Revisione DTS (sola lettura)

Scope: i 9 file in `dts/` indicati nel task. Verifiche incrociate solo in
`docs/AUDIO.md` e `docs/TESTLOG.md` (citati dai sorgenti). Kernel 6.12/7.2
come dichiarati nei commenti. Nessuna build eseguita.

## ALTA

1. **Rail digitale QCA6390 collegato al regolatore sbagliato (varianti base e plus).**
   `sm8250-xiaomi-umi.dts:112-113`, `sm8250-xiaomi-umi-plus.dts:32-33`:
   `vddpmu-supply` e `vddrfa0p95-supply` puntano a `vreg_s6a_0p95`.
   In pratica: PM8009 S2 (il `vdd-wlan-dig` downstream) resta senza consumer,
   il dominio digitale del PMU non è alimentato e la scheda PCIe resta in
   `Detect.Quiet` — è esattamente il sintomo documentato in
   `sm8250-xiaomi-umi-wifi.dts:53-59` e in
   `sm8250-xiaomi-umi-common.dtsi:526-534`. Le due varianti si contraddicono:
   `wifi.dts:58-59` usa già `<&vreg_s2f_0p95>`.
   Fix minimo: in entrambi i file sostituire i due riferimenti con
   `<&vreg_s2f_0p95>` (label definita in `common.dtsi:535`; il nome
   `vreg_s2f_0p5` è un residuo fuorviante ma innocuo).

## MEDIA

2. **Header audio con indirizzo amplificatore sbagliato.**
   `sm8250-xiaomi-umi-audio.dtsi:10-12` dichiara gli amp a `0x40` e `0x41`,
   ma il nodo è `@42` (`:53-56`) e `docs/AUDIO.md:226` prova su hardware che
   `0x41` non risponde in I2C (`0x42` sì); `0x41` è la variante CSOT dello
   stock dtbo. Chi si fida dell'header "corregge" il nodo e il secondo amp
   (e la card audio) non probano più.
   Fix minimo: header → `0x40` (bottom speaker) e `0x42` (top receiver),
   misurato su questa unità; `0x41` non usare.

3. **`gpio-reserved-ranges` allargato oltre il necessario (variante wifi).**
   `sm8250-xiaomi-umi-wifi.dts:121-122` sostituisce le riserve di `common`
   con `<28 4>, <40 4>`, liberando tutto il tile NORTH (4-19, 22-27, 66-84,
   92-124) tranne due blocchi. In pratica gpiolib legge allo init i registri
   di pin mai usati, alcuni dei quali `common.dtsi:684-715` documenta come
   potenzialmente abortanti (SError non recuperabile → panic/WDT). Inoltre
   audio (`audio.dtsi:35,58,61`, GPIO112-114) e bq25970 (`xiaomi-umi-battery.dtsi:93`,
   GPIO68) funzionano solo grazie a questo override, non dichiarato dove sono consumati.
   Fix minimo: tenere riservati i range inutilizzati e liberare solo i pin
   effettivamente usati (20, 21, 68, 79, 81, 112-114, 124).

4. **Firmware GPU con estensione `.mbn` vecchia (plus).**
   `sm8250-xiaomi-umi-plus.dts:65` usa `a650_zap.mbn`, ma
   `sm8250-xiaomi-umi.dts:184-199` e `sm8250-xiaomi-umi-wifi.dts:172-185`
   documentano che il driver 6.12 carica via `qcom_mdt_load()` e vuole
   `qcom/a650_zap.mdt` + segmenti `.bXX` con stesso prefisso.
   In pratica zap non si carica e la probe Adreno fallisce.
   Fix minimo: `firmware-name = "qcom/a650_zap.mdt";` come nelle altre varianti.

5. **Due definizioni in conflitto del nodo `/battery`.**
   `sm8250-xiaomi-umi-common.dtsi:89-95` (4.45 V, 4780 mAh, 18.3 Wh, senza
   `constant-charge-current-max`) e `xiaomi-umi-battery.dtsi:24-32`
   (4.40 V, 4680 mAh, 18.4 Wh, 1.5 A) definiscono entrambi `battery: battery`.
   `sm8250-xiaomi-umi-wifi.dts:34,111` include entrambi: i nodi si fondono e
   per le proprietà ripetute vince l'ultimo, quindi fg/charger leggono valori
   diversi da quelli dichiarati in `common` (e la capacità di progetto cambia
   di 100 mAh a seconda di chi "vince").
   Fix minimo: una sola definizione — togliere `/battery` da `common.dtsi`
   tenendo canonico `xiaomi-umi-battery.dtsi` (o viceversa, allineando i valori).

## BASSA

6. **Nodo touch stale nella variante plus (disabilitato).**
   `sm8250-xiaomi-umi-plus.dts:136-156`: bus `&i2c3`, `IRQ_TYPE_EDGE_FALLING`
   (`:144`), reset `GPIO_ACTIVE_LOW` (`:145`). Il file verificato su hardware
   usa `&i2c13`, `IRQ_TYPE_LEVEL_LOW`, reset attivo alto
   (`sm8250-xiaomi-umi-touch.dtsi:125,134,206-207`).
   Oggi è innocuo (`status="disabled"`, nessun driver `st,fts` mainline),
   ma riabilitarlo così prova sul bus sbagliato con polarità invertite.
   Fix minimo: cancellare il blocco; per il touch includere `…-touch.dtsi`.

7. **Stati pinctrl orfani per il reset WCD938x.**
   `sm8250-xiaomi-umi-audio.dtsi:326-339` definisce `umi_wcd_reset_default/sleep`,
   mai referenziati; il nodo `wcd938x` (`:80-83`) ha `reset-gpios` ma nessun
   `pinctrl-names`. In pratica gli stati non vengono mai applicati e il mux
   del pin dipende da residui di ABL/gpiod.
   Fix minimo: aggiungere `pinctrl-names/pinctrl-0/pinctrl-1` al nodo, o cancellare gli stati.

8. **GPIO-hog su pin di funzione ignota.**
   `sm8250-xiaomi-umi-wifi.dts:145-150` forza GPIO124 `output-high` per sempre
   ("try it", `:140-144`: il downstream lo legge solo in diagnostica).
   In pratica un pin ignoto resta pilotato e un hog lo rende non richiedibile
   da altri consumer (`-EBUSY`, stesso meccanismo descritto a `:152-167`).
   Fix minimo: togliere l'hog finché la funzione del pin non è nota.

9. **MAC address hardcoded nel DTS condiviso.**
   `sm8250-xiaomi-umi-wifi.dts:222`: `[00 03 7f 12 a4 a4]` fisso nel DTB.
   In pratica lo stesso boot image su due unità = stesso MAC sulla rete.
   Fix minimo: accettabile solo per la singola unità; altrimenti MAC da
   userspace (`ip link set … address`) o da partizione dati, non dal DTS.

10. **Header di `sm8250-xiaomi-umi.dts` descrive uno stadio che non è più il suo.**
    `:9-22` dice che il nodo pannello `**默认不 include**` (non incluso di
    default) e che non avviene modeset, ma `:77` include attivamente
    `xiaomi-umi-panels.dtsi` (stadio tre, come dice `:64-76`).
    In pratica chi si aspetta il boot "solo simpledrm" ottiene attach DSI e modeset.
    Fix minimo: aggiornare l'header di testa allo stadio effettivo.

11. **Commenti sull'aritmetica di `gpio-reserved-ranges` non corrispondono al codice.**
    `sm8250-xiaomi-umi-common.dtsi:698-715` descrive lo split come
    `<4 8>` + `<13 11>` (13-23 riservati, GPIO20/21 inutilizzabili; ripetuto in
    `sm8250-xiaomi-umi.dts:103-105`), ma il codice a `:717` è
    `<13 7>, <21 3>`: GPIO20 risulta libero (e 79/81/124 sono scavati senza
    menzione). In pratica la documentazione è falsa e GPIO20 è valido, quindi
    gpiolib lo legge allo init contro la regola di sicurezza enunciata.
    Fix minimo: allineare commento e codice decidendo se GPIO20 è voluto libero.

## Aree pulite (verificate, nessun difetto riscontrato)

- `xiaomi-umi-panels.dtsi`: 1080×2340 coerente con `0x438×0x924`; DSC
  slice 540×65 divide il pannello (2×36), 4 lane, dimensioni fisiche plausibili.
- `sm8250-xiaomi-umi-common.dtsi`: framebuffer simplefb (stride 4320,
  area < 0x2300000) e ramoops (record 4 KiB, console 1 MiB → dump 3 MiB =
  768 record, conti al `:250-270` corretti).
- `umi-dtbo-stubs.dtsi`: 224 nodi `stub-0..223`, `reg` sequenziali senza
  buchi, nessun `compatible` (coerente con `docs/TESTLOG.md:121-126`).
- Duplicazioni innocue: `pm8150b_vbus` identico in `common.dtsi:654-658` e
  `xiaomi-umi-battery.dtsi:79-83` (si fonde senza effetti).
- `sm8250-xiaomi-umi-touch.dtsi`: polarità IRQ/reset e mapping alimentazioni
  (vdd 1.8 V, avdd 3.3 V) coerenti tra le due forme dei driver citate.

## Da verificare

- `sm8250-xiaomi-umi-plus.dts:112-130`: `adsp/cdsp/slpi/venus.mbn` — a
  differenza dello zap (MEDIA 4), qui non è dimostrabile dai soli DTS se
  q6v5 6.12/7.2 accetti `.mbn`; `audio.dtsi:407` usa `adsp.mdt`.
- Reset GPIO114 condiviso dai due CS35L41 (`audio.dtsi:38,61`): la probe del
  secondo può resettare il primo già configurato — dipende dalla sequenza
  driver, fuori dai file in scope.
- Label/prefix scambiati sugli amp: `@40` è RCV ma label `cs35l41_speaker`,
  `@42` è LCV ma label `cs35l41_rcv` (`audio.dtsi:30,47,53,71`); l'ordine
  nel dai-link (`:179`) decide il canale sinistro — verificare sul cablaggio.
- `xiaomi,reset-sequence = <0 1 1 6>` (`xiaomi-umi-panels.dtsi:28`) vs il
  commento `<1 1 0 1 1 10>` in `sm8250-xiaomi-umi.dts:80-85`: semantica driver
  non in scope; verificare che 6 ms post-reset bastino prima dell'init.
- Finding 5: se `dtc -@` accetti o meno il label `battery` duplicato andrebbe
  provato compilando (qui vietato); il conflitto di valori resta in ogni caso.
- Safety di lettura pin20/79/81/124 su 6.12 (MEDIA 3, BASSA 11): la variante
  wifi è dichiarata per 7.2.x (`wifi.dts:30`); su 6.12 non è verificabile da qui.
