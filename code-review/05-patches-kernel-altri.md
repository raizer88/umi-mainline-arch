# 05 — Patch kernel minori (i2c, PCIe, CS35L41, UFS, GPIO)

Scope: i 18 file in `patches/` elencati nel task + doc correlati in `docs/`
(TOUCH, WIFI, AUDIO, UFS-LPM, KONA-COMPATIBLE). Solo lettura del codice; nessun
build/adb. Severità: ALTA = rottura/silenziosa o comportamento sbagliato certo;
MEDIA = errore gestito male con effetto concreto probabile/virtuale secondo il contesto;
BASSA = difetto limitato, ingannevole o circoscritto. I sospetti non decidibili
dai soli file in scope sono in "Da verificare".

## umi-i2c.c (bit-bang)

- **MEDIA — `patches/umi-i2c.c:56-74`** — `gpiod_direction_output/input` ritornano
  un errore che viene sempre ignorato: se uno switch di direzione fallisce (pin
  reserved, pinctrl che rifiuta lo stato), il master continua a "parlare" con
  SDA/SCL nello stato sbagliato e ogni trasferimento fallisce in modo oscuro
  (`-ENXIO` a caso) invece di un errore di probe chiaro. Fix: propagare il
  ritorno almeno in `umi_i2c_probe` per l'idle iniziale e loggare/contare gli
  errori nei percorsi caldi, abortendo il trasferimento al primo fallimento.
- **MEDIA — `patches/umi-i2c.c:71-74,77-96,109,118,136,149`** — nessuno
  clock-stretching: `umi_scl_release()` mette SCL in input e si assume alto,
  mai rilegge il pin né attende con timeout che lo slave lo rilasci. Se il
  controller FTS tiene SCL basso (busy/stretch), il master avanza ugualmente,
  campiona/desincronizza il byte e corrompe la transazione. Fix: dopo aver
  rilasciato SCL, poll su `gpiod_get_value(scl)` con timeout (es. 1 ms) e
  restituire `-ETIMEDOUT` se resta basso.
- **MEDIA — `patches/umi-i2c.c:244-252`** — probe richiede SDA e SCL con
  `GPIOD_OUT_HIGH`, cioè li guida **push-pull alta** per un istante, prima che
  `umi_i2c_set_idle()` li rimetta in input (open-drain via pull-up). Su un bus
  I2C guidare attivamente alto contende con uno slave che in quel momento
  tiri basso (ACK): cortocircuito di driver, sia pure breve, e stato iniziale
  non open-drain. Fix: `GPIOD_ASIS` (o richiesta in input) e poi solo
  `umi_i2c_set_idle()`.
- **BASSA — `patches/umi-i2c.c:25,46,256,272-274`** — `clock-frequency = <400000>`
  nel DT di esempio è ignorata: il driver legge la proprietà solo per il log
  (ritorno di `of_property_read_u32` ignorato, riga 256) e usa sempre
  `UMI_I2C_DELAY_US=4`, cioè ~80 kHz reali (12 µs/bit più overhead GPIO). Il log
  stampa `400000 Hz` o `100000 Hz` a seconda del DT, mai la frequenza vera:
  chi legge il log crede a una velocità che il bus non ha. Fix: derivare il
  delay da `clock-frequency` (con clamp) o non stamparla/non documentarla.
- **BASSA — `patches/umi-i2c.c:158-189,217`** — dichiara `I2C_FUNC_SMBUS_EMUL`
  ma in `umi_xfer_msg` ignora `I2C_M_IGNORE_NAK` (un NACK su msg con quel flag
  deve essere tollerato, qui torna `-ENXIO`) e non gestisce
  `I2C_M_RECV_LEN`; un client che li usa (sonde SMBus) riceve errori o conteggi
  sbagliati nonostante la funzionalità dichiarata. Fix: onorare IGNORE_NAK
  (trattare il NACK come ok) e RECV_LEN, oppure togliere SMBUS_EMUL.

## CS35L41

- **MEDIA — `patches/sm8250-dual-cs35l41.py:48`** — il C generato ignora il
  ritorno di `snd_soc_dai_set_fmt()` sia nel loop per-DAl sia nel ramo `else`
  (riga 93): se il formato del secondo amp fallisce — esattamente il sintomo
  `-EINVAL` descritto nel docstring — il setup continua in silenzio e
  `hw_params` fallisce più tardi senza traccia della causa. Fix: catturare il
  ritorno e `dev_warn`/`dev_err` (o propagarlo a `sm8250_snd_startup`).
- **BASSA — `patches/sm8250-dual-cs35l41.py:45`** — `slot = min(i, 1)`: con più
  di due codec DAI sullo stesso link, il terzo riusa lo slot RX del secondo
  (stesso canale per due amp) senza alcun avviso. Su umi sono due, quindi
  oggi innocuo, ma è un clamp silenzioso invece di un errore. Fix: se
  `i > 1` loggare errore e saltare/fallire.
- **MEDIA — `patches/cs35l41-ignore-pup.py:34-43`** — il blocco generato
  azzera **ogni** errore di `regmap_read_poll_timeout`, non solo il timeout:
  un `-EIO` da I2C (amp assente/disconnesso, NACK) viene declassato a warning
  e `ret = 0`, così il DAPM prosegue su un amp morto e l'errore vero sparisce.
  Il workaround documentato (timeout PUP/PDN su umi) richiede solo `-ETIMEDOUT`.
  Fix: `if (ret == -ETIMEDOUT) { dev_warn(...); ret = 0; }` e lasciare
  propagare gli altri errori.
