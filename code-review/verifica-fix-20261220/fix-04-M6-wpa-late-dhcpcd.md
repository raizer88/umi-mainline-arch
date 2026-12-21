# Fix 04-M6 (F10) — il timeout WiFi non salta `dhcpcd` e il servizio ritenta

## Modifica fatta

In `deploy/umi-wpa-late.service` il ciclo di polling resta 30 s, ma allo scadere non esce più 1: scrive su stderr l'avviso `umi-wpa-late: wpa_state not COMPLETED after 30s, starting dhcpcd anyway` ed esce 0. Così l'`ExecStart` successivo (`systemctl start dhcpcd@wlan0.service`) viene eseguito anche se l'associazione non è ancora completa; `dhcpcd` attende il carrier. Il caso normale (associazione completa entro 30 s) esce ancora subito 0.

Per il nuovo tentativo ho scelto la variante più semplice, tutta nel service: `Restart=on-failure` e `RestartSec=30s`, senza toccare il timer. `Restart=on-failure` è ammesso con `Type=oneshot` (solo `always`/`on-success` sono rifiutati) e con `RemainAfterExit=yes` un'avvio riuscito resta attivo senza essere ripetuto; un fallimento (per esempio `wpa_supplicant`/`dhcpcd` non ancora pronti, o errore di `systemctl`) viene ritentato dopo 30 s, abbastanza da non colpire il limite predefinito di 5 avvii in 10 s. Non ho aggiunto `OnUnitActiveSec` al timer perché il comportamento di `OnUnitActiveSec` dopo un `oneshot` fallito è incerto; `Restart=` nel service è più semplice e non richiede modifiche al timer.

## File:righe toccati

- `deploy/umi-wpa-late.service:10-11` — commento aggiornato: al timeout si avvisa e si prosegue.
- `deploy/umi-wpa-late.service:12` — `echo` dell'avviso su stderr e `exit 0` al posto di `exit 1`.
- `deploy/umi-wpa-late.service:15-17` — commento, `Restart=on-failure`, `RestartSec=30s`.

Nessuna modifica a `deploy/umi-wpa-late.timer` (resta solo `OnBootSec=90s`).

## Controlli eseguiti

- Riletti `deploy/umi-wpa-late.service` e `deploy/umi-wpa-late.timer` prima della modifica.
- `git diff --check -- deploy/umi-wpa-late.service` — nessun errore di whitespace.
- Riletti il diff e il file finale; il comando tra apici singoli usa solo doppi apici all'interno e nessun apice singolo.
- Tentato `sh -n` sul frammento: la sandbox nega l'esecuzione di WSL (`E_ACCESSDENIED`) e Git Bash non riesce a creare il signal pipe (`Win32 error 5`), quindi la verifica sintattica non è stata eseguita.
- Nessuna build e nessuno script di progetto eseguito; non ho eseguito `systemd-analyze verify` né provato il servizio sul device. La compatibilità di `Restart=on-failure` con `Type=oneshot` l'ho controllata sulla documentazione systemd corrente e sul sorgente v253 (`service_verify`), non sul systemd del telefono.

## Dubbi

- Il fix presuppone, come il finding, che il `dhcpcd` di Arch attenda il carrier e ottenga il lease quando l'associazione arriva; sul device non l'ho verificato.
- Se `dhcpcd` parte ma non ottiene mai il lease, il servizio resta riuscito e `Restart=on-failure` non interviene: il retry copre i fallimenti del servizio, non l'assenza di lease.
- `RestartSec=30s` è una scelta prudente non derivata da una misura; l'avvio del servizio può quindi slittare di 30 s in caso di errore transitorio.
