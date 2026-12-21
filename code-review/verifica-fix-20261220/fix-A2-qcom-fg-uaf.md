# Fix A2 — UAF di `batt_info` nel remove di qcom-fg

## Modifica fatta

Aggiunto un mutex dedicato `chip->batt_info_lock` che protegge sia la pubblicazione sia la lettura di `chip->batt_info`:

- in probe il puntatore ottenuto da `power_supply_get_battery_info()` viene prima assegnato a una variabile locale e poi pubblicato in `chip->batt_info` sotto il mutex;
- le tre get `VOLTAGE_MIN_DESIGN`, `VOLTAGE_MAX_DESIGN` e `CHARGE_FULL_DESIGN` passano ora da `qcom_fg_get_design_property()`, che acquisisce lo stesso mutex, controlla `chip->batt_info` e dereferenzia il campo solo mentre lo tiene; se il puntatore è NULL restituisce `-ENODATA`;
- `qcom_fg_put_batt_info()` prende il mutex, salva il puntatore, azzera `chip->batt_info`, rilascia il mutex e solo dopo chiama `power_supply_put_battery_info()`. È usato sia in `err_destroy_wq` sia in `qcom_fg_remove()`. Così, dopo l'azzeramento, nessuna get può vedere ancora il puntatore e la get che lo aveva già letto ha già finito la dereferenza prima che il put liberi l'oggetto.

La power supply resta registrata con `devm_power_supply_register()` e non viene chiamato `power_supply_unregister()` manualmente: con il campo azzerato sotto il mutex ogni get raggiungibile durante il resto del remove ritorna `-ENODATA`, quindi non serve anticipare la deregistrazione devm.

## File:righe toccati

- `power/qcom_fg.c:103` — nuovo campo `struct mutex batt_info_lock`.
- `power/qcom_fg.c:891-920` — `qcom_fg_get_design_property()`: guard NULL sotto mutex e lettura dei tre campi protetta; `-ENODATA` se NULL.
- `power/qcom_fg.c:979-983` — le tre property di design dispatchano all'helper.
- `power/qcom_fg.c:1185-1196` — `qcom_fg_put_batt_info()`: azzera sotto mutex prima del put, fuori dal mutex.
- `power/qcom_fg.c:1201,1214,1279-1287` — variabile locale, `mutex_init()` e pubblicazione di `batt_info` sotto mutex in probe.
- `power/qcom_fg.c:1407-1408` — `err_destroy_wq` usa l'helper (prima il put era seguito dall'azzeramento).
- `power/qcom_fg.c:1427` — `qcom_fg_remove()` usa l'helper al posto del put diretto.

## Controlli eseguiti

- Lettura del diff e delle sezioni modificate di `power/qcom_fg.c`.
- `git diff --check -- power/qcom_fg.c`: nessun errore.
- Nessuna build, nessuno script del progetto e nessun test runtime eseguiti (vietati dalla consegna); la compilazione C non è stata verificata.

## Dubbi

- La correttezza si basa sulla garanzia kernel che `get_property` e remove concorrano davvero sul mutex; non è provata a runtime in questa sessione.
- Le get delle altre property restano raggiungibili durante il remove come prima; questa modifica chiude solo la finestra su `batt_info`, come richiesto dal finding. Il leak di `batt_info` sui due return diretti del probe pmi8994 (F2) resta un finding distinto e non è stato toccato.
