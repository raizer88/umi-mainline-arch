# Review 03 — Fuel gauge e charger Qualcomm PM8150B

**Ambito:** `power/qcom_fg.c`, `power/qcom_pm8150b_charger.c`; consultati solo `docs/BATTERY.md` e gli header citati nel codice. Nessuna build/esecuzione.

## ALTA

- **ALTA** `power/qcom_fg.c:1336,1347-1355` — notifier registrato ma mai deregistrato in remove; `chip->nb` resta nella catena del charger dopo che devm libera `chip`, con UAF al prossimo `power_supply_changed`.
  `status_changed_work` (programmato a :1142-1144) non viene cancellato in remove: se scade dopo free, `power_supply_changed(chip->batt_psy)` usa memoria liberata.
  Fix: in remove, se registrato, `power_supply_unreg_notifier(&chip->nb)` e `cancel_delayed_work_sync(&chip->status_changed_work)`.
- **ALTA** `power/qcom_fg.c:1220-1234,942-950` — la psy è registrata prima di `power_supply_get_battery_info()`; una lettura concorrente di `VOLTAGE_*_DESIGN`/`CHARGE_FULL_DESIGN` dereferenzia `batt_info==NULL`.
  Fix: guard `if (!chip->batt_info) return -ENODATA;` in `qcom_fg_get_property` (l'API richiede la psy già registrata).
- **ALTA** `power/qcom_pm8150b_charger.c:766-769,877,911-915,952-958` — `smb5_init_hw()` abilita charging prima che probe scriva float voltage da DT (:911) e prima di watchdog/AICL (voci successive della seq); l'HW carica con float/ICL da bootloader.
  Se probe fallisce dopo (:879-936), o al remove (driver senza `.remove`), charging resta ON senza driver che lo supervisioni.
  Fix: clear enable in testa alla seq, enable solo a fine probe dopo float, e clear su unwind/remove.

## MEDIA

- **MEDIA** `power/qcom_pm8150b_charger.c:659-665` — handler bat-ov: `regmap_read` non controllato e `status` non inizializzato; su errore testa stack indeterminato e può generare evento spurio. Fix: controllare rc e inizializzare `status=0`.
- **MEDIA** `power/qcom_pm8150b_charger.c:568-588` — health: il bit BAT_OV viene solo loggato, poi sovrascritto dal risultato di temperatura: `POWER_SUPPLY_HEALTH_OVER_VOLTAGE` non è mai restituita (e log ripetuto a ogni polling sysfs). Fix: se BAT_OV, restituire `POWER_SUPPLY_HEALTH_OVER_VOLTAGE`.
- **MEDIA** `power/qcom_pm8150b_charger.c:492-494,504-513,531-532` — status work ignora errori: lettura online fallita = offline senza retry/log; rc di `regmap_update_bits(CMD_APSD)` sovrascritto/ignorato; rc di `smb5_set_current_limit()` ignorato prima di `power_supply_changed`. Fix: controllare ogni rc, log + retry ritardato su errore transitorio.
- **MEDIA** `power/qcom_pm8150b_charger.c:784-789` — "Disable watchdog" incompleto: la maschera su `WD_CFG` omette `WDOG_TIMER_EN_BIT` (BIT(0), :243); se il bootloader lo ha lasciato attivo, resta attivo (timeout azzerati a :785). Fix: aggiungere `WDOG_TIMER_EN_BIT` alla maschera con val 0, previa verifica dell'encoding timeout.
- **MEDIA** `power/qcom_pm8150b_charger.c:774-777` — il commento promette default SDP 500 mA ma la voce imposta solo `USBIN_MODE_CHG_BIT`; nessuna scrittura a `USBIN_CURRENT_LIMIT_CFG` (500000/50000=10 step) in init: fino ad APSD completata (:496-531) vale il limite reset/bootloader. Fix: scrivere il limite 500 mA in seq prima dell'enable, o abilitare charging solo dopo il primo set.
- **MEDIA** (solo percorso pre-Gen3/pmi8994, non PM8150B) `power/qcom_fg.c:235-251,313-317,384,447` — `spin_lock` tenuto durante `regmap_bulk_read/write` (sleeping) in request/release/read/write SRAM: "sleeping function called from invalid context". Fix: sostituire gli spinlock SRAM con mutex.
- **MEDIA** (solo pmi8994) `power/qcom_fg.c:1248-1258,1265-1329,1347-1355` — `create_singlethread_workqueue()` senza controllo NULL e senza destroy su tutti i rami di errore successivi: leak wq e possibile work su `chip` già liberato. Fix: check NULL; distruggere wq in remove e in ogni unwind dopo la creazione (o devm).
- **MEDIA** `power/qcom_fg.c:1070-1076` — `qcom_fg_clear_ima()`: se `qcom_fg_iacs_clear_sequence()` fallisce (rc<0) ritorna 0 (errore inghiottito); se riesce ritorna -EAGAIN. Logica invertita. Fix: `if (ret) return ret; return -EAGAIN;`

## BASSA

- **BASSA** `power/qcom_fg.c:515,911-913` — formula capacità produce sempre 1..99 (mai 0/100): il fallback `STATUS_FULL` a `temp==100` è irraggiungibile. Fix: allineare scala/formula al range reale del registro e check `>=100` (o `>=99` documentato).
- **BASSA** `power/qcom_fg.c:800-801` — soglie JEITA gen3/gen4: `(5*temp)/10` tronca il mezzo grado (risoluzione 0,5 °C dichiarata nel commento). Fix: `*val = temp*5 - 300;` (deci-°C, base -30 °C).
- **BASSA** `power/qcom_pm8150b_charger.c:466-471` — `set_current_limit`: divisione tronca; valori 1..49999 µA diventano step 0 (limite nullo) senza errore. Fix: arrotondare o rifiutare valori sotto uno step.
- **BASSA** `power/qcom_pm8150b_charger.c:541-546` — `smb5_get_iio_chan`: se non in charging o lettura stato fallisce, CURRENT_NOW/VOLTAGE_NOW restituiscono 0 con successo, mascherando VBUS presente ed errori IIO/regmap. Fix: leggere sempre i canali e propagare gli errori.
- **BASSA** `power/qcom_fg.c:1230,1325` e `power/qcom_pm8150b_charger.c:900,952-958` — `batt_info` acquisito e mai rilasciato su errore probe (FG: -EPROBE_DEFER a :1325 dopo :1230; charger: nessun put/remove): leak a ogni reprobe. Fix: devm action o `power_supply_put_battery_info()` negli unwind.
- **BASSA** (doc) `docs/BATTERY.md:40-41` vs `power/qcom_pm8150b_charger.c:921` — la doc elenca 3 IRQ usati e omette `usbin-plugin`, che è obbligatorio in probe. Fix: aggiornare la doc.

## Da verificare (non accertabile dal solo codice)

- `power/qcom_fg.c:816-831,730-758,860-864` — Gen4 temperature `raw*10` senza `-2730`/scaling degli altri gen, e current/voltage Gen3 riusati per PM8150B: servono unità/segno RRADC/PARAM da datasheet. Se errati, TEMP/CURRENT_NOW e il fallback di STATUS (:921-926) sono sbagliati.
- `power/qcom_pm8150b_charger.c:452-475` — get CURRENT_MAX legge `AICL_STATUS (0x108)`, set scrive `USBIN_CURRENT_LIMIT_CFG (0x370)`: verificare semantica HW (programmato vs effettivo post-AICL) e readback dopo set; incluso il valore reset/ICL effettivo nella finestra di :774.
- `power/qcom_pm8150b_charger.c:911-913` — formula float `(...-3487500)/7500+1` senza bounds-check (valori fuori range wrappano sulla maschera 8 bit): verificare encoding datasheet code→V; con DT umi 4,4 V il codice è 127.
- `power/qcom_fg.c:1188-1215,1237-1263` — probe scrive registri MEMIF/IMA/DMA per ogni gen (PM8150B: `memif_base=0x300`) senza request-access/lock e senza IRQ mem-avail (creati solo per pmi8994): verificare che la mappa Gen4 accetti questa init; se non li accetta, resta inefficace e probe prosegue anche in errore per il difetto a :1070.
- `power/qcom_pm8150b_charger.c:934,952-958` — `dev_pm_set_wake_irq()` non devm e driver senza remove: verificare se il core 6.12 lo pulisce da solo a device_del; altrimenti resta un wakeirq residuo dopo unbind.
- `power/qcom_fg.c:18-25` — macro di compatibilità su `get_by_phandle`: su kernel più nuovi può rompere la build se l'API vecchia sparisce. Target dichiarato 6.12 (`docs/BATTERY.md:34-36`): ok lì, da rivalutare al bump.

## Pulito / verificato senza difetti

- IRQ e work del charger sono devm (`devm_request_threaded_irq`, `devm_delayed_work_autocancel` :830,:905): nessun UAF equivalente sul remove per quei sottosistemi.
- `smb5_get_prop_status` (:431-449) copre tutti gli 8 valori della maschera 3 bit; nessun default raggiungibile.
- Accessi SRAM: offset/len dei chiamanti restano entro la word da 4 byte (:396-418,:459-481); nessun off-by-one evidente nei loop.
- Nessuno script nei due file in scope: punti `set -e`/`pipefail` non applicabili. Nessun path hardcoded oltre costanti di registro/DT.
