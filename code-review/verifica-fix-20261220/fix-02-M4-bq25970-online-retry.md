# Fix 02-M4 — retry dello `status_changed_work` su errore di `ONLINE`

## Modifica fatta

In `bq2597x_read_typec_online()` un errore di `power_supply_get_property(ONLINE)` non termina più il lavoro in modo definitivo: la funzione lascia intatti `charge_state` e `usb_present` (ultimo stato valido; nessun errore viene trattato come offline), aggiorna un ritardo di retry che raddoppia da 1 s fino a un tetto di 30 s (`BQ2597X_ONLINE_RETRY_MS`, `BQ2597X_ONLINE_RETRY_MAX_MS`) e riarma `status_changed_work` con `mod_delayed_work()`, poi ritorna ancora l'errore. Il notifier continua a fare `return NOTIFY_OK` e il worker a uscire sul `ret`, ma il work è già riarmato in entrambi i casi; `mod_delayed_work()` accorcia anche un work già pendente (i 30 s del notifier o i 5 s del retry di `bq2597x_update_charge_enable()`). A ogni lettura `ONLINE` riuscita il ritardo torna a 1 s (azzeramento del campo sotto `charging_disable_lock`). Il ramo unplug del notifier è invariato: `cancel_delayed_work_sync()` cancella il retry pendente e poi disabilita la carica.

## File:righe toccati

- `power/bq25970_charger.c:64-65` — nuovi `BQ2597X_ONLINE_RETRY_MS` (1000 ms) e `BQ2597X_ONLINE_RETRY_MAX_MS` (30000 ms).
- `power/bq25970_charger.c:322` — nuovo campo `online_retry_delay_ms` in `struct bq2597x` (zero da `devm_kzalloc`).
- `power/bq25970_charger.c:2248-2268` — ramo errore di `bq2597x_read_typec_online()`: calcolo del delay con backoff, log e `mod_delayed_work(system_wq, &bq->status_changed_work, ...)`.
- `power/bq25970_charger.c:2271` — azzeramento del delay solo dopo una lettura `ONLINE` riuscita (la successiva scrittura di `charge_state`/`usb_present` è già solo in questo ramo, `2272-2273`).
- Il punto di chiamata del worker (`power/bq25970_charger.c:2316-2318`) e quello del notifier (`:2335-2337`) non sono stati modificati; l'unplug resta a `:2343` (`cancel_delayed_work_sync()`).

## Controlli eseguiti

- `git diff --check -- power/bq25970_charger.c` — nessun errore di whitespace.
- Ricerca di tutte le chiamate a `bq2597x_read_typec_online()`: sono solo worker (`2316`) e notifier (`2335`); entrambi escono sul `ret`, quindi il riarmo dentro l'helper copre i due percorsi del finding. Lettura del contesto modificato.
- Nessuna build e nessuno script del progetto eseguiti (file C, non applicabile il controllo `ast.parse` riservato ai `.py`). Comportamento su hardware non provato.

## Dubbi

- Il backoff è un tetto sul ritardo, non un limite di tentativi: con un errore permanente il work continua a girare ogni 30 s e logga ogni fallimento. La scelta evita il busy loop e mantiene il recupero dopo un errore transitorio lungo; un errore non viene classificato per errno, quindi anche un errore non transitorio viene ritentato con lo stesso backoff.
- `mod_delayed_work()` è l'API del workqueue usata per accorciare un work già armato: va confermata con gli header del kernel 6.12 in una build, non eseguita qui.
