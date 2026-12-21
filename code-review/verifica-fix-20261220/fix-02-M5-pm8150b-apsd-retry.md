# Fix 02-M5 — retry con backoff per gli errori APSD diversi da `-EAGAIN`

## Modifica fatta

`smb5_status_change_work()` non termina più in modo definitivo quando `smb5_apsd_get_charger_type()` ritorna un errore diverso da `-EAGAIN` (per esempio `-EIO`): logga `rc` con `dev_err()` e riarma `status_change_work` con un backoff esponenziale che parte da 1 s e raddoppia fino a un tetto di 30 s (`APSD_RETRY_MS`, `APSD_RETRY_MAX_MS`, nuovo campo `apsd_retry_delay_ms` in `struct smb5_chip`). Il primo errore transitorio quindi riprogramma il work a 1 s; una lettura riuscita, un ritorno a `-EAGAIN` o un'unplug (`!usb_online`) azzerano il backoff, così un nuovo plug riparte da 1 s.

Il ramo dedicato a `-EAGAIN` è invariato: rilegge `APSD_RERUN_BIT` e rischedula a 1 s. Il nuovo backoff vale solo per `rc < 0 && rc != -EAGAIN`.

## File:righe toccati

- `power/qcom_pm8150b_charger.c:258-259` — definizioni di `APSD_RETRY_MS` (1000 ms) e `APSD_RETRY_MAX_MS` (30000 ms).
- `power/qcom_pm8150b_charger.c:295,307` — documentazione e nuovo campo `apsd_retry_delay_ms` in `struct smb5_chip` (azzerato da `devm_kzalloc`).
- `power/qcom_pm8150b_charger.c:506` — variabile locale `unsigned int delay`.
- `power/qcom_pm8150b_charger.c:520-522` — `apsd_retry_delay_ms = 0` quando il cavo non è online.
- `power/qcom_pm8150b_charger.c:533-545` — ramo `rc < 0 && rc != -EAGAIN`: calcolo del backoff con tetto, log e `schedule_delayed_work(..., msecs_to_jiffies(delay))`.
- `power/qcom_pm8150b_charger.c:547` — azzeramento del backoff prima dei rami `-EAGAIN` e di successo.
- `power/qcom_pm8150b_charger.c:549-557` — ramo `-EAGAIN` non modificato nella logica (resta il rerun APSD a 1 s).

## Controlli eseguiti

- `git diff --check -- power/qcom_pm8150b_charger.c` — nessun errore di whitespace.
- Lettura del diff e del contesto modificato: con `rc=-EIO` si entra nel ramo `rc < 0 && rc != -EAGAIN` che chiama `schedule_delayed_work()`; con `rc=-EAGAIN` si entra nel ramo dedicato che rifà APSD e rischedula a 1 s.
- Ricerca di tutti gli usi di `apsd_retry_delay_ms`: solo reset su offline/`-EAGAIN`/successo, calcolo e log nel ramo errore; nessun altro percorso lo consulta.
- Nessuna build e nessuno script del progetto eseguiti (file C, non applicabile `ast.parse`); comportamento su hardware non provato.

## Dubbi

- Il rate limit è un tetto sul ritardo, non un numero massimo di tentativi: un errore permanente continua a far girare il work ogni 30 s e a loggare ogni fallimento, evitando il busy loop ma non arrestando del tutto i retry. È la stessa scelta del fix 02-M4 per `ONLINE`; se si preferisce un limite di tentativi serve un contatore separato.
- Il backoff si azzera anche su `-EAGAIN` (letture APSD riuscite, solo DTC non pronto): dopo un errore transitorio seguito da `-EAGAIN` il primo retry torna a 1 s, mentre il ramo `-EAGAIN` continua il proprio ciclo come prima.
- `schedule_delayed_work()` è la stessa API usata dai rami online e `smb5_set_current_limit()`; non è stato usato `mod_delayed_work()`. Va confermato con gli header del kernel 6.12 in una build, non eseguita qui.
