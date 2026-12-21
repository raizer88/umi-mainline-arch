# Verifica fix 2026-12-20 — power/battery

Perimetro rivisto su `git diff HEAD -- power/bq25970_charger.c power/qcom_pm8150b_charger.c power/qcom_fg.c power/bq25970_reg.h config/umi.config`, con lettura del contesto e di `docs/BATTERY.md`, `docs/CPU-FREQ.md`, `dts/xiaomi-umi-battery.dtsi`. Solo lettura: nessuna build, nessuna esecuzione.

## Esito per file

| file | fix nel diff | giudizio (OK / DA CORREGGERE / MIGLIORE POSSIBILE) |
|---|---|---|
| `power/bq25970_charger.c` | accumula gli errori di init e li restituisce; riattiva le letture DT con default; valida molte soglie; corregge maschera ADC e bound del canale; whitelist ID; errori/status in get/set property; sostituisce `msleep` con delayed work; gestione IRQ suspend/resume; cleanup e defer in probe; rimuove i toggle skip_reads/skip_writes; abilita la carica standalone da IRQ | **DA CORREGGERE** (restano fix incompleti su carica standalone, errori e soglia AC_OVP) |
| `power/bq25970_reg.h` | `IBAT_REG_STATUS_MASK` usa lo shift IBAT; `VOUT_OVP_ENABLE/DISABLE` passano a 0/1 | **OK** (macro coerenti; nessun uso nel `.c`) |
| `power/qcom_fg.c` | sostituisce spinlock SRAM con mutex; capacity 0..100 e STATUS a `>=100`; temperatura gen3 in deci-°C; guard su `batt_info`; corregge `clear_ima`; controllo workqueue e unwind con put/destroy; deregistra notifier e cancella status work in remove | **DA CORREGGERE** (UAF in remove; leak su errori pmi8994) |
| `power/qcom_pm8150b_charger.c` | controlla rc di status work/IRQ/health; restituisce HEALTH_OVERVOLTAGE; disabilita charging in init e riabilita a fine probe con azione devm; rifiuta i valori non nulli <50000uA e i valori >4950000uA; WDOG completo; ICL iniziale 500mA; IIO senza guard sullo stato; put di `batt_info` con azione devm | **DA CORREGGERE** (manca retry su errore APSD non `-EAGAIN`; limite corrente ancora troncato per valori non multipli) |
| `config/umi.config` | rimuove le due righe contraddittorie `=y` di CPR/CPUFREQ_HW lasciando il `is not set` in fondo; aggiunge `CONFIG_SND_SOC_SM8250=m` | **OK** (coerente con `docs/CPU-FREQ.md:3-5,71`; nome modulo da verificare nel kernel tree) |

## Finding residui

### F1 — ALTA — UAF di `batt_info` durante il remove del fuel gauge

- **Gravità:** ALTA
- **File/righe:** `power/qcom_fg.c:1389` (put); guard interessati `power/qcom_fg.c:947-960`.
- **Scenario concreto:** root fa `echo <platform-device> > /sys/bus/platform/drivers/qcom-fg/unbind` mentre un lettore apre `voltage_min_design`/`voltage_max_design`/`charge_full_design` di `qcom-battery`. `qcom_fg_remove()` chiama `power_supply_put_battery_info(chip->batt_psy, chip->batt_info)` ma non azzera `chip->batt_info`; la power supply è devm, quindi la sua `get_property` resta raggiungibile fino al ritorno di remove e il devres la deregistra solo dopo.
- **Effetto osservabile:** la get vede il puntatore ancora non NULL, supera il guard e dereferenzia `struct power_supply_battery_info` già rilasciato; lettura UAF, possibile crash o valori arbitrari.
- **Fix minimo:** quiescere/deregistrare la power supply prima del put (senza aggiungere un secondo unregister rispetto al devm) oppure azzerare `batt_info` e sincronizzare le get; dopo il put nessun percorso deve poter usare il puntatore.

### F2 — BASSA — leak di `batt_info` su due errori pmi8994

- **Gravità:** BASSA
- **File/righe:** `power/qcom_fg.c:1254` e `power/qcom_fg.c:1263`.
- **Scenario concreto:** su un device `qcom,pmi8994-fg`, dopo `power_supply_get_battery_info()` a riga 1242, fallisce `of_irq_get_byname("mem-avail")` oppure `create_singlethread_workqueue()`.
- **Effetto osservabile:** il probe ritorna direttamente (`return irq` / `return -ENOMEM`) senza il nuovo `err_destroy_wq:`; la reference di `batt_info` resta acquisita e si perde a ogni retry/rebind. Gli altri errori successivi usano correttamente il unwind.
- **Fix minimo:** sostituire i due return con `goto err_destroy_wq` (oppure con un unico error path che esegua il put); lo stesso label è già sicuro anche con `sram_wq == NULL`.

### F3 — MEDIA — `bq2597x_set_present()` sporca la cache prima di `init_device`: il retry non riprova

- **Gravità:** MEDIA
- **File/righe:** `power/bq25970_charger.c:1707-1722` (la cache è scritta a 1711; init e return a 1715-1721).
- **Scenario concreto:** un consumer in-kernel usa `power_supply_set_property(..., POWER_SUPPLY_PROP_PRESENT, 1)` (la callback è a `power/bq25970_charger.c:1869-1873`, anche se non è scrivibile via sysfs). `bq2597x_init_device()` fallisce, per esempio per un NACK I2C o per una soglia `-EINVAL`; la funzione ritorna l'errore ma `bq->usb_present` è già diventato `true`. Il chiamante ritenta lo stesso PRESENT=1: `changed` è falso e la funzione ritorna 0 senza invocare di nuovo l'init.
- **Effetto osservabile:** il retry dichiara successo ma il charger non è inizializzato/abilitato; lo stato cached e quello hardware restano incoerenti finché non si passa da un PRESENT=0.
- **Fix minimo:** aggiornare `usb_present` solo dopo che `bq2597x_init_device()` è riuscito (o ripristinare il valore precedente in caso di errore), così un retry con lo stesso valore esegue davvero la reinizializzazione.

### F4 — MEDIA — il refresh di PRESENT da hardware non ripara l'IRQ perso: la carica resta spenta

- **Gravità:** MEDIA
- **File/righe:** `power/bq25970_charger.c:1828-1836` (lettura di `VBUS_INSERT` e aggiornamento cache) e `power/bq25970_charger.c:2102-2113` (l'unica riabilitazione standalone è nell'IRQ handler).
- **Scenario concreto:** dispositivo standalone (è il caso del DT umi, che non ha la property `typec`); si inserisce VBUS ma l'edge su GPIO68 non viene consegnato (oppure l'IRQ fallisce l'I2C nel percorso standalone). L'utente legge `present`: la get legge `REG_0D`, vede `VBUS_INSERT=1`, restituisce 1 e aggiorna `usb_present`, ma non chiama `bq2597x_enable_charge(true)` né programma un work. Se l'IRQ non arriva, `CHG_EN` resta 0.
- **Effetto osservabile:** `present=1` ma `status=not charging` e batteria che non carica, proprio nello scenario di IRQ perso che il nuovo commento dichiara di voler coprire. Simmetricamente, dopo un unplug senza IRQ la get azzera `usb_present` ma lascia `CHG_EN=1`.
- **Fix minimo:** in modalità standalone riconciliare lo stato completo in un work (non solo la get): su transizione di VBUS eseguire l'enable/disable, controllarne il ritorno e notificare `power_supply_changed`; perlomeno far guidare enable e disable dallo stesso bit appena letto.

### F5 — MEDIA — enable/check della carica ignorano i return e possono copiare un `bool` non inizializzato

- **Gravità:** MEDIA
- **File/righe:** `power/bq25970_charger.c:2104-2112`, `power/bq25970_charger.c:2224-2240`, `power/bq25970_charger.c:2259-2272`.
- **Scenario concreto:** durante un IRQ standalone, nello status worker dopo i 30 s o nel ramo unplug del notifier, `bq2597x_enable_charge()` riesce o fallisce e `bq2597x_check_charge_enabled()` restituisce un errore SMBus. I tre ritorni non vengono testati; le variabili locali `enabled` non sono inizializzate e `bq2597x_check_charge_enabled()` scrive `*enabled` solo quando il read riesce (`power/bq25970_charger.c:423-426`). Si finisce poi con `bq->charge_enabled = enabled;` usando un valore indeterminato.
- **Effetto osservabile:** in caso di errore I2C l'abilitazione non viene ritentata né loggata (la carica può restare spenta per tutto il plug); il campo cached diventa arbitrario. Oggi `charge_enabled` non è letto altrove, quindi l'effetto immediato è assenza di diagnostica/retry più comportamento indefinito, non un successivo uso osservabile del campo.
- **Fix minimo:** inizializzare `enabled = false`, controllare il return di entrambe le chiamate, loggare l'errore e aggiornare `charge_enabled` solo se la lettura è riuscita; su errore transitorio riprogrammare un retry ritardato.

### F6 — MEDIA — errore di lettura di `ONLINE` annulla il retry della carica senza riarmarlo

- **Gravità:** MEDIA
- **File/righe:** `power/bq25970_charger.c:2251-2253` (notifier) e `power/bq25970_charger.c:2227-2229` (worker).
- **Scenario concreto:** su plug il notifier chiama `bq2597x_read_typec_online()` e `power_supply_get_property(ONLINE)` ritorna un errore transitorio, oppure il worker a 30 s riceve quell'errore alla sua prima riga. La funzione logga e ritorna `NOTIFY_OK` / termina il work senza riprogrammarlo; non esiste un altro evento che riporti `usb_present=true` e abiliti la carica.
- **Effetto osservabile:** la carica resta disabilitata per tutto il plug (fino a un nuovo cambio ONLINE) nonostante il notifier sia registrato; l'errore viene sì loggato, ma la correzione non ripete il lavoro.
- **Fix minimo:** su errore transitorio di `ONLINE` riarmare `status_changed_work` con un ritardo breve (gestendo il caso di unplug come cancellazione), invece di uscire in via definitiva; conservare l'ultimo stato valido e non trattare l'errore come offline.

### F7 — BASSA — `set_acovp_th` accetta 18 ma programma il codice speciale 6.5 V

- **Gravità:** BASSA
- **File/righe:** `power/bq25970_charger.c:771-779` (bound e calcolo `val`); `power/bq25970_reg.h:86-90`.
- **Scenario concreto:** DT `ti,bq2597x,ac-ovp-threshold = <18>` (oppure chiamata al setter con 18). `MASK=0x07`, `BASE=11`, `LSB=1`: il check `threshold > 11 + 7*1` è falso per 18, poi `val=(18-11)/1=7`. Lo stesso codice 7 è quello hardcoded per `BQ2597X_AC_OVP_6P5V` (65) alle righe 776-777. Il caso attuale del DT umi usa 14, quindi non scatta oggi.
- **Effetto osservabile:** per la soglia lineare 18 viene programmato il valore speciale 6.5 V del blocco AC OVP, non la soglia richiesta; il bound superiore promette un range che non è rappresentabile (il codice 7 è riservato).
- **Fix minimo:** cambiare il massimo lineare a `BASE + 6*LSB` (17) escludendo 18 dal ramo lineare, mantenendo 65 come unico valore che scrive il codice 7; aggiungere il caso 18 a un test dei limiti.

### F8 — MEDIA — APSD con errore diverso da `-EAGAIN` termina il work senza retry

- **Gravità:** MEDIA
- **File/righe:** `power/qcom_pm8150b_charger.c:526-529` (uscita); errori che producono rc negativi `power/qcom_pm8150b_charger.c:355-369`.
- **Scenario concreto:** `usbin-plugin` schedula il work a 1.5 s; `smb5_get_prop_usb_online()` riesce e dice online, poi `smb5_apsd_get_charger_type()` riceve un `-EIO` transitorio da una regmap_read di `APSD_STATUS` o `APSD_RESULT_STATUS`. Il ciclo esce con `rc != -EAGAIN`; la condizione a 526 è `rc < 0 && rc != -EAGAIN` e fa `return` senza rischedulare. Il successivo ramo riservato a `-EAGAIN` non viene raggiunto e non c'è un retry ritardato.
- **Effetto osservabile:** al primo plug il charger resta al limite iniziale di 500 mA (imposto dalla nuova sequenza), invece del limite DCP/CDP da 3.3/3.0 A, o comunque al limite precedente; `CURRENT_MAX` continua a riportare il valore vecchio finché non arriva un altro IRQ di plug/ICL.
- **Fix minimo:** per ogni `rc < 0` loggare e rischedulare il work a 1 s (come già fatto per online e per `smb5_set_current_limit()`); `-EAGAIN` può anche rifare APSD, ma gli errori transitori non devono uscire definitivamente.

### F9 — BASSA — il limite di corrente ancora tronca i valori non multipli di 50 mA

- **Gravità:** BASSA
- **File/righe:** `power/qcom_pm8150b_charger.c:471-480`.
- **Scenario concreto:** scrittura utente di `current_max` = 75000 µA. Il nuovo check rifiuta solo 1..49999; 75000 lo passa e `val_raw = 75000 / 50000 = 1`, cioè 50 mA. Stesso risultato per 99999 → 50 mA, mentre 75000 era un valore apparentemente valido e la sysfs lo accetta con successo.
- **Effetto osservabile:** il valore letto/atteso non corrisponde a quello programmato, sempre per difetto; il fix chiude solo il caso che finiva a step 0, non gli altri resti.
- **Fix minimo:** arrotondare esplicitamente (per eccesso o al più vicino) oppure rifiutare con `-EINVAL` i valori non multipli di `CURRENT_SCALE_FACTOR`, documentando la scelta.

## Da verificare

- **API 6.12 e fallback Type-C** — `power/bq25970_charger.c:2345-2355`: il fallback a `power_supply_get_by_name()` è dentro `if (!bq->typec_psy)`. Se in 6.12 `power_supply_get_by_phandle()` ritorna `ERR_PTR(-ENODEV)` quando la property manca (come in altre versioni), il `NULL` non arriva mai; sul DT umi attuale (`dts/xiaomi-umi-battery.dtsi:89-119`, nessuna property `typec`) il fallback al nome legacy viene saltato e si va direttamente allo standalone. Non decidibile senza header/source del kernel 6.12; da verificare anche il valore di ritorno nel caso di psy non ancora registrata.
- **ID raw del chip** — `power/bq25970_charger.c:1283-1293`: la whitelist confronta il byte intero con `0x00/0x51/0x16/0x10`, mentre `BQ2597X_DEV_ID_MASK=0x0F` (`power/bq25970_reg.h:439-445`) e i valori non sono compatibili con la maschera. Se sul dispositivo il byte contiene bit di revisione/stato, il nuovo `-ENODEV` rifiuta un chip prima accettato. Serve il valore reale di `REG_13` (dmesg non contenuto nel repo) o il datasheet BQ25970/25968/SC8551 per decidere bit e costanti; la scelta è già segnalata come bloccata in `code-review/domande/nuove-8.md`.
- **Semantica di `destroy_workqueue()` con delayed work armata** — `power/qcom_fg.c:300-301, 1266-1267, 1372-1374, 1391-1392`: né `err_destroy_wq` né `qcom_fg_remove()` chiamano `cancel_delayed_work_sync(&chip->sram_release_access_work)` prima di distruggere la workqueue. Il worker viene armato per 500 ms dopo un accesso SRAM riuscito (quindi può essere pendente se un successivo set-threshold fallisce o se c'è unbind). Se `destroy_workqueue()` 6.12 non annulla i timer delayed non ancora scaduti, il timer/worker può eseguire dopo la free → UAF. Da verificare sul sorgente del kernel; se serve, aggiungere la cancellazione sincrona in entrambi i path.
- **Nomi API del kernel** — non ci sono header del kernel nel repo: `POWER_SUPPLY_HEALTH_OVERVOLTAGE`, `devm_add_action_or_reset`, `devm_delayed_work_autocancel`, `power_supply_get_by_phandle`, `devm_power_supply_get_by_reference` (macro in `power/qcom_fg.c:19-26`) vanno confrontati con il tree 6.12. I nomi sono usati coerentemente nel file, ma il solo repository non prova la compilazione.
- **Wake IRQ non rilasciato** — `power/qcom_pm8150b_charger.c:985-987` e driver senza `.remove` a `1008-1014`: `dev_pm_set_wake_irq()` non è devm; va verificato se il core 6.12 lo ripulisce a `device_del` o se serve `devm_add_action_or_reset(..., dev_pm_clear_wake_irq, ...)`/rimozione.
- **Dipendenza e disponibilità del nuovo modulo audio** — `config/umi.config:387`: `CONFIG_SND_SOC_SM8250=m` è il simbolo atteso da `docs/AUDIO.md:105-107`; senza kernel tree/build non è verificato che il simbolo esista con quel nome, che le sue dipendenze (`SND_SOC_QCOM_COMMON`/componenti Q6) siano `=m` compatibili e che il modulo finisca nell'initramfs/rootfs usato da `modprobe`. Serve `out/.config` e `sound/soc/qcom/Kconfig`.
- **Default DT del BQ** — `power/bq25970_charger.c:1347-1359, 1386-1391, 1430-1434`: il DTS umi non dichiara bat-ocp, bat-ocp-alarm, bat-ucp-alarm e sense-resistor, quindi valgono 8000/7000/3000 mA e 2 mOhm. Anche se le protezioni sono disabilitate nel DT (`dts/xiaomi-umi-battery.dtsi:97-104`), il sense-resistor e i default restano dati HW non deducibili dal repo; verificare resistenza reale, range del chip e che i default siano sicuri per la cella (il `constant-charge-current-max-microamp` del DT è 1.5 A).
- **Limite iniziale 500 mA vs override** — `power/qcom_pm8150b_charger.c:775-810`: la scrittura di `USBIN_CURRENT_LIMIT_CFG=10` (500 mA) avviene prima di azzerare `ICL_OVERRIDE`; va verificato sul datasheet PM8150B che il registro sia realmente il limite applicato in quel punto e che 10 corrisponda a 500 mA (il commento a riga 259 dice "1/40th of an amp" mentre il fattore è 50000 uA, cioè 1/20). Stesso dubbio per la semantica di `set_current_limit()` che scrive `USBIN_CURRENT_LIMIT_CFG` ma legge `AICL_STATUS`.
- **Formula float voltage senza bound** — `power/qcom_pm8150b_charger.c:962-966`: il calcolo `(voltage_max_design_uv - 3487500) / 7500 + 1` resta senza controllo di range e viene passato a un campo a 8 bit; il DT umi con 4.4 V dà 127, ma un valore DT diverso può wrappare. Serve datasheet/encoding per stabilire il bound corretto; non è stato cambiato dal diff.
