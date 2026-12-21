# Fix 03-M5 — ripristinato `local-mac-address` in `wifi.dts` e allineata `docs/WIFI.md`

## Modifica fatta

In `dts/sm8250-xiaomi-umi-wifi.dts` (nodo `wifi@0` sotto `&pcieport0`) è
stata rimessa la property `local-mac-address = [00 03 7f 12 a4 a4];`, con la
stessa sintassi usata prima in `HEAD` (commit `248fae4`). Il commento italiano
è stato aggiornato: è il MAC misurato su questa unità, stabile tra i boot;
senza la property il firmware QCA6390 ne genera uno nuovo a ogni avvio. Il DTB
è condiviso, quindi su più unità dello stesso DTB va spostato in un overlay
per-unità. È stato rimosso il suggerimento userspace (`ip link set ... address`
o partizione dati) e non è stato aggiunto alcun servizio userspace.

In `docs/WIFI.md`, §13 "固定 MAC": aggiunto in testa un paragrafo che indica
che il `local-mac-address` fisso è di nuovo presente nel DTS attuale
(`dts/sm8250-xiaomi-umi-wifi.dts`, nodo `wifi@0` sotto `&pcieport0`) con
`00:03:7f:12:a4:a4`, MAC misurato su questa unità e stabile tra i boot, con il
limite del DTB condiviso (overlay per-unità per più unità). Aggiunta anche la
nota che `ip link set wlan0 address ...` funziona solo a caldo e non è
persistente. Le altre parti della sezione (`.link`/`MACAddress=`, snippet DT
e spiegazione ath11k) non sono state modificate; le vecchie
`gpio-reserved-ranges` menzionate nella doc non sono state toccate.

## File:righe toccati

- `dts/sm8250-xiaomi-umi-wifi.dts:204-208` — commento aggiornato e property
  `local-mac-address` ripristinata.
- `docs/WIFI.md:750-754` — nuovo paragrafo in testa alla §13.
- `docs/WIFI.md:765-766` — nota su `ip link set` non persistente.
- Nuovo file `code-review/verifica-fix-20261220/fix-03-M5-wifi-mac-restore.md`.

## Controlli eseguiti

- `git log -p -- dts/sm8250-xiaomi-umi-wifi.dts` e
  `git show HEAD:dts/sm8250-xiaomi-umi-wifi.dts`: confermata la sintassi
  esatta della property già usata prima, `[00 03 7f 12 a4 a4];`.
- `git diff --check -- dts/sm8250-xiaomi-umi-wifi.dts docs/WIFI.md`: nessun
  errore.
- Riletto il diff dei due file: la property è dentro `wifi@0` sotto
  `&pcieport0`, la §13 non propone più il metodo userspace come soluzione e
  `ip link set` è dichiarato non persistente; il punto `ip link show wlan0`
  dopo due reboot resta coerente col MAC fisso nel DT.
- In `docs/WIFI.md` ho verificato che i caratteri di controllo preesistenti
  restino invariati e che i due paragrafi aggiunti usino gli stessi line
  ending LF.
- Nessuna build, nessuno script del progetto e nessun `dtc` eseguiti; nessun
  file `.py` toccato (quindi nessun controllo `ast.parse`).

## Dubbi

- `wifi.dtb` non è stato compilato né avviato: la validità della property e la
  stabilità del MAC tra i boot non sono state riprovate qui.
- Il DTB condiviso con lo stesso MAC su più unità resta un limite noto: la
  soluzione per-unità (overlay) è documentata ma non implementata in questo
  fix, come da decisione.
- La §13 di `docs/WIFI.md` contiene già in `HEAD` caratteri di controllo
  anomali (es. `\x00`, `\x07`, `\x0c` e parole tronche); non li ho corretti
  perché estranei al finding, quindi il diff li lascia invariati.
