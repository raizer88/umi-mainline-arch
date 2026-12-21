# Audio assente — i2c3/CS35L41 bloccato da GPIO119/120 riservati (21/12/2026)

## Sintomo

Dopo il boot persistente #16: Chromium/YouTube senza audio. `umi-audio-init`
usciva con `umi-audio: no sm8250 card; giving up`; `/proc/asound/cards` era
vuoto (`--- no soundcards ---`). Il retry manuale di `umi-audio-init` falliva
ugualmente (non era solo la boot race).

## Causa

`dmesg`:

```
sm8250-pinctrl f100000.pinctrl: error -EINVAL: pin-119 (98c000.i2c)
sm8250-pinctrl ... could not request pin 119 (GPIO_119) from group gpio119
geni_i2c 98c000.i2c: Error applying setting, reverse things back
```

`sm8250.dtsi`: `i2c3` (98c000) usa `pinctrl-0 = <&qup_i2c3_default>`, che
richiede **gpio119 e gpio120**. Le `gpio-reserved-ranges` del flavor Wi-Fi
(`<92 20>, <115 9>`) riservavano 115-123, quindi 119/120 inclusi: il bus I2C
degli amplificatori CS35L41 (`0x40`, `0x42`) non partiva e la scheda `sm8250`
non veniva creata. Stessa classe di regressione del pin 80 PCIe.

## Modifica

`dts/sm8250-xiaomi-umi-wifi.dts` (anche nella copia `bingo/umi-mainline`):
`<92 20>, <115 9>` -> `<92 20>, <115 4>, <121 3>`, lasciando liberi
112-114 e 119-120. Commento aggiornato.

## Verifica

- `dtb-only.sh` OK; DTB decodificato: range `0x73 0x04`, `0x79 0x03` (115-118,
  121-123), quindi 119/120 liberi.
- `boot-umi-audiofix.img` = 16.338.944 byte, SHA-256
  `e116541506858b1668e0bdf0455f14d60b4315271e191cf76013d72f16851679`;
  scritto su `/dev/sde50` con readback `cmp` identico; reboot normale.
- Dopo il reboot: kernel `6.12.94-umi #17 SMP PREEMPT Mon Dec 21 19:44:49 UTC 2026`;
  `cat /proc/asound/cards`: `0 [X10]: sm8250 - Xiaomi Mi 10`.
- `i2c-3` presente; `3-0040` e `3-0042` entrambi CS35L41 (revision B2).
- `umi-audio-init.service` attivo: `umi-audio: ready (card 0, digital 100%, analog 100%)`.
- `amixer -c 0 sget 'TERT_MI2S_RX Audio Mixer MultiMedia1'`: Playback [on].
- PulseAudio: default sink `alsa_output.platform-sound.HiFi__Speaker__sink`;
  campioni digitali 913/913, analogici 20/20.
- Volume del sink trovato a 15% al primo controllo dopo il reboot: alzato a
  100% con `pactl set-sink-volume @DEFAULT_SINK@ 65536` (come da
  `deploy/pulse/99-umi.conf`).
- Tono WAV 440 Hz 0.5 s riprodotto con `paplay` come utente `umi` (exit 0);
  `hw_params`: `S16_LE`, 2ch, 44100 Hz, `MMAP_INTERLEAVED`, period 1440,
  buffer 4320.

## Da confermare

Non posso sentire l'uscita fisica: manca la conferma dell'utente che il tono
o YouTube siano udibili. Se dopo il volume 100% resta muto, il successivo
sospetto è il `MMAP_INTERLEAVED` mostrato da `hw_params` (vedi docs/AUDIO.md,
"Known gaps").

Snapshot: `snapshots/fixes-20261221-audio-i2c3-gpio119.patch` — 231.082 byte,
SHA-256 `7016B2277E8B4E9420D46A52B6FF007E410B5E2A751E0FFB105BCC465C352932`,
63 file, +2454/-851.
