# Fix 02-M2 — riconciliazione standalone nel work esistente

## Modifica fatta

In modalità standalone (senza `typec_psy`) la get di `PRESENT` legge ancora `VBUS_INSERT` da `REG_0D`, aggiorna `vbus_present`/`usb_present` e, solo quando il bit letto differisce dalla cache, schedula subito lo `status_changed_work` già esistente. Nel work è stato aggiunto un ramo standalone che rilegge `VBUS_INSERT`, allinea la cache, chiama `bq2597x_enable_charge()` con lo stesso bit (enable o disable), ne logga l'eventuale errore, rilegge `CHG_EN` con `bq2597x_check_charge_enabled()` (aggiornando `charge_enabled` solo se la lettura riesce) e infine chiama `power_supply_changed()`. Il percorso Type-C/notifier e l'IRQ handler standalone non sono stati modificati.

`status_changed_work` viene ora inizializzato per tutti i modi (prima solo con `typec_psy`) e cancellato in modo sincrono sia sull'unwind di probe sia in remove, anche in standalone. Nessun thread nuovo.

## File:righe toccati

- `power/bq25970_charger.c:1815-1851` — get `PRESENT`: calcolo della transizione e `schedule_delayed_work(&bq->status_changed_work, 0)` in standalone.
- `power/bq25970_charger.c:2234-2267` — nuova `bq2597x_standalone_reconcile()`.
- `power/bq25970_charger.c:2269-2279` — dispatch del worker al percorso standalone.
- `power/bq25970_charger.c:2411-2412` — `INIT_DELAYED_WORK` prima della registrazione della psy.
- `power/bq25970_charger.c:2482-2483` — `cancel_delayed_work_sync` sull'unwind di probe.
- `power/bq25970_charger.c:2558-2570` — remove: unregister del notifier se Type-C, cancel sempre del work, poi `power_supply_put`.

## Controlli eseguiti

- `git diff --check -- power/bq25970_charger.c` — nessun errore di whitespace.
- Lettura del contesto modificato e del diff; nessuna build e nessuno script del progetto eseguito (file C, non applicabile il controllo `ast.parse` riservato ai `.py`). Comportamento su hardware non provato.

## Dubbi

- La riconciliazione è nel work, quindi è asincrona rispetto alla sysfs read: una lettura immediata di `status` subito dopo `present` può ancora vedere `CHG_EN` vecchio finché il work non gira. Lo stato restituito da `present` è comunque quello hardware letto.
- In caso di errore transitorio di `enable_charge` l'errore viene loggato ma non viene riarmato un retry ritardato (aspetto del finding F5 separato, non toccato).
- Se una get corre in parallelo a un IRQ normale sulla stessa transizione, il work può essere schedulato comunque: l'operazione è idempotente e può produrre solo una notifica in più, senza cambiare lo stato.
