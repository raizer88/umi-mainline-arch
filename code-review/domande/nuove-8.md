# C8 — `power/bq25970_charger.c:1272-1281` — maschera dell'ID ambigua rispetto alle costanti

Data: 10/12/2026 (mandato 2, punto C8) — **BLOCCATA**: serve una scelta di progetto.

## Difetto (confermato)

`bq2597x_detect_device()` confronta il **byte intero** di `REG_13` con le costanti degli ID:

```c
ret = bq2597x_read_byte(bq, BQ2597X_REG_13, &data);
if (ret == 0) {
        bq->part_no = (data & BQ2597X_DEV_ID_MASK);
        bq->part_no >>= BQ2597X_DEV_ID_SHIFT;

        pr_err("detect device:%d\n", data);
        if (data == SC8551_DEVICE_ID || data == SC8551A_DEVICE_ID)
                bq->chip_vendor = SC8551;
        else if (data == BQ25968_DEV_ID)
                bq->chip_vendor = BQ25968;
        else if (data == BQ25970_DEVICE_ID)
                bq->chip_vendor = BQ25970;
        else {
                pr_err("unknown device id:0x%02x\n", data);
                return -ENODEV;
        }
}
```

Se `REG_13` porta anche bit di stato (o un bit di revisione) il chip vero viene
rifiutato con `-ENODEV` e il charger non si registra. Il mandato chiede di
«mascherare i soli bit dell'ID (`data & 0x0F`) e loggare il byte grezzo».

## Perché non l'ho applicato

La maschera `0x0F` **non è compatibile** con le costanti già definite in
`power/bq25970_reg.h`, e applicarla alla lettera cambierebbe il riconoscimento
dei chip:

| costante | valore | `& 0x0F` |
|---|---|---|
| `SC8551_DEVICE_ID` | `0x00` | `0x00` |
| `BQ25970_DEVICE_ID` | `0x10` | **`0x00`** ← collide con SC8551 |
| `BQ25968_DEV_ID` | `0x16` | `0x06` |
| `SC8551A_DEVICE_ID` | `0x51` | **`0x01`** ← perde i bit 4 e 6 |

Cioè: `BQ2597X_DEV_ID_MASK = 0x0F` (usato per `part_no`) e i valori delle
costanti si contraddicono. Con `data & 0x0F` un BQ25970 non sarebbe più
distinguibile da uno SC8551, e uno SC8551A non sarebbe più riconoscibile.
Scegliere una maschera significa quindi decidere **quali bit** di `REG_13` sono
l'ID — e questo non è deducibile dal codice: il commento della mask non dice
nulla e il driver non ha altri usi di `REG_13`.

## Le tre strade possibili (tutte richiedono una decisione)

1. **Maschera più larga** (es. `0x7F`), assumendo che l'unico bit non-ID sia il
   più alto. Copre il caso «bit di stato in posizione 7» citato dalla review e
   mantiene distinguibili tutti e quattro gli ID.
2. **Confronto per famiglia**: riconoscere il chip da `(data & 0x0F)` quando il
   valore è `0x00`/`0x06`, e distinguere BQ25970 da SC8551 col bit 4
   (`data & 0x10`), con una logica esplicita a due livelli.
3. **Rilassare solo il rifiuto**: tenere il confronto col byte intero e, se non
   combacia, ricadere sul comportamento del driver TI originale
   (`bq->chip_vendor = BQ25970`) loggando il byte grezzo come warning, invece di
   `-ENODEV`.

## Cosa serve per decidere

Il layout dei bit di `REG_13` dal datasheet del **BQ25970** (e, per coerenza,
quelli di BQ25968 e SC8551/SC8551A): quali bit sono l'ID di parte e quali
eventualmente stato/revisione. Con quello, `BQ2597X_DEV_ID_MASK` e i valori delle
costanti vanno allineati, e la maschera diventa ovvia.

Verifica richiesta dal mandato, una volta scelta la strada: i quattro ID ammessi
passano, un ID inventato no.
