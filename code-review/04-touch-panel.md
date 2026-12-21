# Review 04 — Touch FTS e pannello umi

**Ambito:** `patches/fts-umi.c`, `patches/panel-xiaomi-umi.c`; consultati solo header citati nel codice e `docs/TOUCH.md`, `docs/DISPLAY.md`, `docs/BUILD.md`. Nessuna build/esecuzione.

## ALTA

- **ALTA** `fts-umi.c:1340-1345` — `echo x <un solo byte> > cmd`: `wlen = nvals-1 = 0`, `return -EINVAL` dopo `mutex_lock` a :1323 e prima dell'`unlock` a :1373. Il mutex resta bloccato per sempre: ogni accesso successivo (IRQ thread, poll, altri sysfs) si appende. Fix: controllare `wlen` prima del lock o `goto out_unlock`.
- **ALTA** `fts-umi.c:1550-1553,1775-1780,991` — `irq_on` non rispecchia lo stato reale dell'IRQ: `enable_irq` incondizionato se `kick`/`scanning`; ma se l'IRQ thread ha fatto `disable_irq_nosync` a :991 (`irq_on` resta `true`), `enable 0` richiama `disable_irq` (:1398) sbilanciando il depth, e `resume` può abilitare un IRQ già attivo. Fix: un solo owner dello stato (conteggio depth gestito nel thread, `irq_on` aggiornato lì), `enable/disable` solo se il flag combacia.
- **ALTA** `panel-xiaomi-umi.c:871-881` — `drm_panel_add` prima di `devm_backlight_device_register`; se quest'ultimo fallisce, probe ritorna senza `drm_panel_remove`: il panel resta registrato in DRM con `ctx` devm che viene liberato → UAF al prossimo modeset. Fix: `drm_panel_remove` prima del `return` (come già fatto a :897), o registrare backlight prima di `drm_panel_add`.
- **ALTA** `fts-umi.c:1680-1684` vs `docs/TOUCH.md:355` — range hardcoded 1080×2340 mentre il vendor riporta X 0..1079 / Y 0..2339; `touchscreen_parse_properties` (:1686) sovrascrive solo se DT ha `touchscreen-size-*`. Con DT senza quelle proprietà, valori fuori range (es. x=1080) vengono clippati dal core. Fix: leggere da DT/sysinfo o impostare max 1079/2339.

## MEDIA

- **MEDIA** `fts-umi.c:1394-1400,1734-1739` + `panel-xiaomi-umi.c:911-914` — sysfs creati con `device_create_file` e mai rimossi (`device_remove_file` assente in entrambi): al remove/unbind restano voci puntanti a `ts`/`ctx` liberati (devm). Scrittura post-remove = UAF. Fix: `devm_device_create_file` o rimozione esplicita in remove.
- **MEDIA** `fts-umi.c:1630-1728` — probe non attende mai `umi_panel_ready` (`panel-xiaomi-umi.c:109,909`): il commento del pannello promette `-EPROBE_DEFER` fino a panel ready, ma `fts-umi.c` non lo legge mai. Il touch parte prima che VCOM/ELVSS siano stabili (il bug descritto in `docs/TOUCH.md`). Fix: in probe, `if (!READ_ONCE(umi_panel_ready)) return -EPROBE_DEFER;`.
- **MEDIA** `fts-umi.c:1746-1783` — suspend/resume incoerenti: suspend ferma solo il poll e azzera `awake` ma lascia IRQ armato e `scanning=true`; resume chiama `fts_power_on` (re-enable regolatori già attivi: `regulator_enable` è refcounted, ma reset+handshake ripetuti sprecano tempo e possono disturbare il flex) e poi `enable_irq`+poll anche se IRQ già attivo. Fix: suspend deve `disable_irq` e azzerare `irq_on`; resume non deve riaccendere se non spento.
- **MEDIA** `fts-umi.c:588-604,1072-1087,822-831` — `ready` mai controllato: se il `CONTROLLER_READY` (0x03) non arriva entro 300 ms si prosegue come se nulla fosse (log "NOT ready" ma `fts_power_on` ritorna 0, `fts_soft_reset` ritorna 0). Chip non partito + scan mode scritto a vuoto. Fix: `if (!ready) return -ETIMEDOUT;`.
- **MEDIA** `panel-xiaomi-umi.c:691,729` — `xiaomi,clockrate` e `xiaomi,dsc-slice-per-pkt` letti in `cfg` ma mai usati: il clock DSI resta quello calcolato da msm dai timing (:474), `slice_per_pkt` non entra in `dsc_cfg`. Se il DT dichiara 682 MHz (docs/DISPLAY.md:53) ma i porch danno un clock diverso, nessuno se ne accorge. Fix: usare `clockrate` come controllo/warning, `dsc_slice_per_pkt` per validare `slice_count`/`chunk_size` o rimuoverlo dal DT.
- **MEDIA** `panel-xiaomi-umi.c:139-185,187-249` — `umi_panel_send_one/send_seq` restituisce 0 su dtype sconosciuto (:182-183): un pacchetto non riconosciuto viene saltato in silenzio e la sequenza prosegue. Se è un comando critico (es. PPS con plen sbagliato), il pannello si comporta male senza traccia. Fix: ritornare `-EINVAL` su dtype ignoto (o almeno `dev_err` + contatore) e propagare l'errore.
- **MEDIA** `fts-umi.c:1313-1321` — il filtro `0xA4` in `cmd_store` blocca `A4 00 02/03` da sysfs ma `enable 3/4/5/6` li invia comunque via `fts_panel_init`; e `docs/TOUCH.md:334-345` documenta che `A4 00 03` due volte per boot wedgia il DSI in modo non recuperabile. Nessun guard nel driver contro doppia init. Fix: flag `panel_init_done` che rifiuti la seconda init; allineare filtro sysfs e `enable`.
- **MEDIA** `fts-umi.c:1379-1556` — `enable` accetta 0..8 con semantiche sperimentali (panel init, ioff, gesture) esposte a chiunque scriva in sysfs (0200 = solo root, ma resta un'interfaccia che può spegnere il pannello). Nessuna verifica di `powered` prima di `fts_start_scan` nei casi 2..8 se `power_on` è fallito in precedenza ma `powered` è rimasto settato da un handshake parziale. Fix: `if (!ts->powered) return -ENODEV;` a inizio azioni scan-only.

## BASSA

- **BASSA** `fts-umi.c:121-143,156-180` — costanti FTS definite ma quasi tutte inutilizzate (`FTS_LOAD_SYNC_FRAME_*`, `FTS_EV_USER_REPORT/DEBUG`, `IER_ENABLE`): codice morto che suggerisce falsi percorsi. Fix: rimuovere o usare.
- **BASSA** `fts-umi.c:486-496,481-484` — `fts_read_sysinfo` stampa `d[16..17]` come "fw" e `d[22..23]` come "cfg"; `docs/TOUCH.md:389-390` dice che il vero CONFIG VER è `d[20..21]` e `d[22..23]` è project id. Log fuorviante. Fix: correggere offset o etichetta.
- **BASSA** `panel-xiaomi-umi.c:685-690` — `/10` su `width_mm/height_mm` se `>=100`: euristica fragile (un DT corretto in mm con pannello ≥100 mm verrebbe diviso). Fix: dichiarare l'unità in DT (0.1 mm) e dividere sempre, o usare proprietà separata.
- **BASSA** `panel-xiaomi-umi.c:474` — `mode->clock` calcolato come `ht*vt*framerate/1000` con `framerate` default 60 se DT manca (:739-740): su pannello 90 Hz senza proprietà, clock sbagliato silenziosamente. Fix: rendere `xiaomi,framerate` obbligatoria in probe.
- **BASSA** `fts-umi.c:1717-1721` — `device_create_file` senza controllo del ritorno: se una creazione fallisce, probe continua con sysfs parziale. Fix: controllare e fare unwind con `devm_device_create_file`.

## Pulito / verificato ok

- Bit-bang I2C: START/STOP/repeated-start e ACK/NACK corretti (`fts-umi.c:236-352`); `fts_read_events` drena la FIFO come da vendor (byte 7 = residui, clamp a `FTS_STACK_DEPTH-1`).
- Ordine di power-on touch (vdd → load vote avdd → avdd, :1045-1062) con rollback su errore; `fts_power_off` inverte correttamente.
- Pannello: parser sequenze con bounds check `i+7+plen > len` (:203), `sleep-in` saltato senza reset (:220-226), `bl_min` rispettato senza forzature in `enable` (:419-430).
- Nessuno script `set -e`/`pipefail` rilevato nei due file C (non applicabile); nessun path/versione hardcoded nei driver oltre a indirizzo 0x49 di default (sovrascrivibile da DT `reg`, :1646).

## Da verificare

- `fts-umi.c:961-964` — poll work si ri-schedula se `scanning`, ma `enable` usa solo IRQ (:1550): i due percorsi non dovrebbero coesistere; da verificare a runtime se il poll viene mai armato fuori da resume.
- `panel-xiaomi-umi.c:909` — `umi_panel_ready` settato una volta sola, mai azzerato in remove: un secondo probe del pannello troverebbe il flag già `true`. Da verificare se il deferred probe del touch dipende da questo.
- `docs/BUILD.md:15` — dichiara `patches/fts-umi.c` "vecchio, non compilato" (si usa `fts521/`): se vero, i finding ALTA/MEDIA su `fts-umi.c` sono su codice morto; verificare quale driver viene effettivamente compilato in `scripts/build.sh`.
- Interpretazione `touchscreen-size-x/y` in DT: senza il DTS non verificabile se :1686 corregge :1680; il range hardcoded resta il rischio se la proprietà manca.
