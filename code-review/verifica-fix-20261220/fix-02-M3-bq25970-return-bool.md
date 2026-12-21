# Fix 02-M3 — return di enable/check e retry ritardato

## Modifica fatta

Ho introdotto `bq2597x_update_charge_enable()`: inizializza `enabled = false`, chiama `bq2597x_enable_charge()`, ne logga l'eventuale errore, chiama comunque `bq2597x_check_charge_enabled()`, ne logga l'errore e aggiorna `bq->charge_enabled` sotto lock solo se la lettura riesce. Se una delle due chiamate fallisce, riprogramma lo `status_changed_work` esistente a 5 secondi (`BQ2597X_CHARGE_RETRY_MS`).

L'helper sostituisce le chiamate non controllate nel ramo standalone dell'IRQ, nella riconciliazione standalone del work, nello status worker Type-C e nel ramo di unplug del notifier. Anche la chiamata diretta del probe standalone passa dall'helper, così il relativo return viene controllato e l'eventuale errore ritentato. Poiché ora l'IRQ può schedulare il work già durante `determine_initial_status()`, ho spostato `INIT_DELAYED_WORK` prima di quella chiamata e cancellato il work nel ramo `-EPROBE_DEFER` per non lasciarlo attivo dopo il ritorno del probe.

## File:righe toccati

- `power/bq25970_charger.c:63` — ritardo di retry `BQ2597X_CHARGE_RETRY_MS` (5000 ms).
- `power/bq25970_charger.c:430-454` — nuovo helper `bq2597x_update_charge_enable()`.
- `power/bq25970_charger.c:2143-2151` — ramo standalone dell'IRQ: usa l'helper e non copia più un `enabled` locale non inizializzato.
- `power/bq25970_charger.c:2258-2278` — `bq2597x_standalone_reconcile()`: usa l'helper (retry incluso).
- `power/bq25970_charger.c:2281-2302` — status worker Type-C: usa l'helper.
- `power/bq25970_charger.c:2304-2327` — ramo unplug del notifier: usa l'helper.
- `power/bq25970_charger.c:2386-2387`, `2409-2412`, `2472` — init del work prima di `determine_initial_status()`, cancel sul defer, helper nel probe standalone.

## Controlli eseguiti

- `git diff --check -- power/bq25970_charger.c` — nessun errore di whitespace.
- Ricerca di tutte le chiamate a `bq2597x_enable_charge()`/`bq2597x_check_charge_enabled()` e lettura del contesto modificato: le chiamate di abilitazione/check dei percorsi interessati passano dall'helper; resta il solo check della get `STATUS`, già con return controllato.
- Nessuna build e nessuno script del progetto eseguiti (file C, non applicabile il controllo `ast.parse` riservato ai `.py`). Comportamento su hardware non provato.

## Dubbi

- Il retry riusa `status_changed_work`: nel percorso Type-C passa ancora da `bq2597x_read_typec_online()`. Un errore di quest'ultima lettura termina il worker senza riarmarlo; è il finding F6 separato e non è stato modificato.
- Un errore I2C persistente continua a riprogrammare il retry ogni 5 s senza limite di tentativi, non essendo richiesto un contatore.
