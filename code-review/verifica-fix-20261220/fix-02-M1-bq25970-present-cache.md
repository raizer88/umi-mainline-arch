# Fix 02-M1 — `usb_present` aggiornato solo dopo l'init riuscito

## Modifica fatta

In `bq2597x_set_present()` il calcolo di `changed` resta sotto `charging_disable_lock`, ma l'aggiornamento della cache (`bq_info` e `bq->usb_present = present`) è stato spostato dopo la chiamata a `bq2597x_init_device()`. Se l'init fallisce, la funzione ritorna ancora l'errore al chiamante senza scrivere `usb_present`, che resta al valore precedente; un retry con `PRESENT=1` trova quindi `changed` vero e ripete `bq2597x_init_device()`. Il percorso di unplug (`present == false`) continua ad aggiornare la cache senza init. Il log della transizione mostra ancora il valore precedente, come prima.

## File:righe toccati

- `power/bq25970_charger.c:1706-1726` — eliminata la scrittura anticipata della cache; il blocco che logga e assegna `bq->usb_present` è ora a `1720-1726`, dopo il controllo dell'errore di init a `1714-1716`.

## Controlli eseguiti

- `git diff --check -- power/bq25970_charger.c` — nessun errore di whitespace.
- Lettura del diff e del contesto di `bq2597x_set_present()`; nessuna build e nessuno script del progetto eseguito (file C, non applicabile il controllo `ast.parse` riservato ai `.py`). Il comportamento su hardware non è stato provato.

## Dubbi

- Resta invariato il fatto che `charging_disable_lock` non viene tenuto durante `bq2597x_init_device()`: due chiamate `set_property(PRESENT=1)` concorrenti possono comunque entrambe vedere `changed` vero ed eseguire l'init. È un problema di serializzazione distinto dal finding e non è stato toccato.
