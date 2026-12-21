# Fix 03-M4 — `plus.dts` include il pannello e accende mdss/DSI/PHY

## Modifica fatta

In `dts/sm8250-xiaomi-umi-plus.dts` è stata portata la stessa catena display
di `sm8250-xiaomi-umi.dts` e `sm8250-xiaomi-umi-wifi.dts`: `&mdss` con
`status = "okay"`, `&mdss_dsi0` con `vdda-supply = <&vreg_l9a_1p2>` e
`status = "okay"`, `&mdss_dsi0_phy` con `vdds-supply = <&vreg_l5a_0p88>` e
`status = "okay"`, include di `xiaomi-umi-panels.dtsi` e override di
`&mdss_dsi0` per `umi-panel@0` con
`reset-gpios = <&tlmm 12 GPIO_ACTIVE_HIGH>`. L'include del touch resta quello
già presente. Corretto anche il nome firmware nel commento di testa da
`a650_zap.mbn` a `a650_zap.mdt`.

## File:righe toccati

- `dts/sm8250-xiaomi-umi-plus.dts:8` — nome firmware nel commento di testa.
- `dts/sm8250-xiaomi-umi-plus.dts:56-80` — catena display e reset del pannello.
- Nuovo file `code-review/verifica-fix-20261220/fix-03-M4-plus-dts-panel.md`.

## Controlli eseguiti

- `git diff --check -- dts/sm8250-xiaomi-umi-plus.dts`: nessun errore.
- Riletto il diff del solo file e confrontate staticamente le nuove dichiarazioni
  con `sm8250-xiaomi-umi.dts:38-96` e `sm8250-xiaomi-umi-wifi.dts:86-106`:
  stessi supply, stessi `status = "okay"`, stesso include del pannello e stesso
  override `reset-gpios`.
- Verificato che `xiaomi-umi-panels.dtsi` definisce `umi-panel@0` con
  `compatible = "xiaomi,umi-panel"` e `status = "okay"` sotto `&mdss_dsi0`,
  che `sm8250-xiaomi-umi-touch.dtsi` abilita `&i2c13` con il client
  `st,fts`, e che `patches/panel-xiaomi-umi.c:979` imposta
  `umi_panel_ready = true` a probe riuscito; quindi il controllo
  `READ_ONCE(umi_panel_ready)` in `fts521/fts.c:3701-3703` non resta più
  permanentemente falso per assenza del pannello nel DTB plus.
- Nessuna build, nessuno script del progetto e nessun `dtc` eseguiti (vincolo
  di modalità): la compilazione di `plus.dtb` non è stata verificata qui.

## Dubbi

- Il DTB plus non è stato compilato in questa sessione: la riuscita della
  compilazione è attesa perché la catena è identica a base/wifi, ma resta da
  confermare con il normale ciclo `dtb-only.sh` fuori da questa modalità.
- Nessun test runtime/hardware: la chiusura effettiva del defer loop del touch
  e il funzionamento del pannello su plus restano da verificare al boot.
- Non ho toccato gli altri DTS né il dtsi del pannello, che include
  `umi-panel@0` senza `xiaomi,no-init` (la riga è commentata), come già avviene
  per base e wifi.
