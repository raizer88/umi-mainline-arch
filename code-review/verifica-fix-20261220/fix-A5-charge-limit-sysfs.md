# Fix A5 — path sysfs del charger e uscita non-zero se manca

## Modifica fatta

Verificato in `power/qcom_pm8150b_charger.c:739` che `power_supply_desc.name` è
`"pm8150b_charger"` (underscore), quindi la directory di classe è
`/sys/class/power_supply/pm8150b_charger/`.

In `deploy/umi-charge-limit`:

- la riga 10 usa ora `CHARGER=/sys/class/power_supply/pm8150b_charger/charging_enabled`;
- la riga 13, se `$CHARGER` non è leggibile, scrive il messaggio
  `umi-charge-limit: $CHARGER not readable` su stderr ed esce con `1`, invece di
  uscire in silenzio con `0`.

In `deploy/README.md:85` il nome del nodo è aggiornato a
`pm8150b_charger/charging_enabled` (underscore).

## File:righe toccati

- `deploy/umi-charge-limit:10` — path con underscore.
- `deploy/umi-charge-limit:13` — errore su stderr ed `exit 1` se il nodo charger non è leggibile.
- `deploy/README.md:85` — nome del nodo con underscore.

## Controlli eseguiti

- Lettura di `power/qcom_pm8150b_charger.c:738-750`: `.name = "pm8150b_charger"` a riga 739.
- Riletto lo script dopo la modifica: path a riga 10 e guardia a riga 13 come sopra.
- `git diff --check -- deploy/umi-charge-limit deploy/README.md` → exit 0.
- `sh -n deploy/umi-charge-limit` non è stato possibile eseguirlo in questa sessione:
  `sh` non è nel PATH di PowerShell e le shell MSYS (`sh.exe`, `dash.exe`) falliscono
  con `couldn't create signal pipe, Win32 error 5`; WSL risponde accesso negato.
  Sintassi della riga modificata controllata a occhio.
- Nessuna build, nessuno script del progetto eseguito e nessun test sul dispositivo:
  il comportamento runtime e il path sysfs reale non sono stati verificati dal vivo.

## Dubbi

- Restano invariati gli `exit 0` silenziosi delle righe 14 e 16/18 quando manca o non è
  leggibile il nodo `qcom-battery/capacity`: il finding riguarda il nodo charger e la fix
  richiesta era minima, quindi non ho toccato la gestione della batteria.
- Fuori dal perimetro indicato restano riferimenti col trattino in `README.md:45` e
  `docs/SYSTEM-INTEGRATION.md:127-131`; non sono stati modificati.
