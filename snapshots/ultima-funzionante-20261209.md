# Snapshot ultima-funzionante-20261209

Stato rilevato il **09/12/2026** sul repo locale `C:\dev\relay-demo\umi-mainline-arch`
(remote `origin` = `https://github.com/raizer88/umi-mainline-arch.git`).

## Identità della snapshot

| Voce | Valore |
|---|---|
| Commit completo | `2e174db4807373efb77ff0b26d37d64dabd5621d` |
| Commit short | `2e174db` |
| Messaggio commit | `deploy: sync with the running device and document the audio install` |
| Data commit | `2026-11-19 10:03:48 +0100` |
| Branch | `master` (upstream `origin/master`) |
| Commit totali | 95 |
| File tracciati | 231 |
| Ahead / behind vs `origin/master` | 0 / 0 |

## Tag

| Voce | Valore |
|---|---|
| Tag creato | **sì**, locale (annotato) |
| Nome tag | `ultima-funzionante-20261209` |
| Oggetto tag | `35661541d4abf896415d5069adc0c0961fcbf782` |
| Messaggio | `stack verificato funzionante sul Mi 10 umi prima del giro di fix del 09/12/2026` |
| Push del tag | **non fatto** |

### Esito del push

```
fatal: unable to access 'https://github.com/raizer88/umi-mainline-arch.git/':
schannel: AcquireCredentialsHandle failed: SEC_E_NO_CREDENTIALS (0x8009030E)
- Nessuna credenziale disponibile nel pacchetto di sicurezza
error: src refspec ultima-funzionante-20261209 does not match any
error: failed to push some refs to 'https://github.com/raizer88/umi-mainline-arch.git'
```

Cause: credenziali HTTPS assenti per `github.com` in questa sessione. Non è stato
insistito e non è stato forzato nulla. Il tag **esiste solo in locale**: su GitHub
non c'è ancora.

Nota: anche `git ls-remote --tags origin` fallisce con lo stesso errore
`SEC_E_NO_CREDENTIALS`, mentre il `git fetch origin` iniziale (con
`-c http.sslBackend=openssl`) non ha riportato errori. La verifica "tutto su GitHub"
resta quindi **parziale**: non è stato possibile interrogare il remote in modo
affidabile. `origin/master` puntava già a `2e174db`, cioè HEAD non ha commit non
pushati secondo l'ultimo fetch.

## Working tree (Windows)

`git status --porcelain`: **21 file modificati + 1 directory non tracciata**.

Modificati (` M`):

```
docs/BATTERY.md
dts/sm8250-xiaomi-umi-audio.dtsi
dts/sm8250-xiaomi-umi-common.dtsi
dts/sm8250-xiaomi-umi-plus.dts
dts/sm8250-xiaomi-umi-wifi.dts
dts/sm8250-xiaomi-umi.dts
patches/cs35l41-ignore-pup.py
patches/fts-umi.c
patches/panel-xiaomi-umi.c
patches/power-supply-charging-enabled.py
patches/sm8250-dual-cs35l41.py
patches/umi-i2c.c
power/bq25970_charger.c
power/qcom_fg.c
power/qcom_pm8150b_charger.c
scripts/build.sh
scripts/config-only.sh
scripts/mk-arch-rootfs.sh
scripts/mk-mini-rootfs.sh
scripts/mkimage.sh
scripts/mkinitramfs.sh
```

Non tracciati (`??`):

```
code-review/
```

Diff complessivo dei file tracciati: 21 file, +433 / -179 righe.

Elenco esatto restituito da `git status --porcelain`:

```
 M docs/BATTERY.md
 M dts/sm8250-xiaomi-umi-audio.dtsi
 M dts/sm8250-xiaomi-umi-common.dtsi
 M dts/sm8250-xiaomi-umi-plus.dts
 M dts/sm8250-xiaomi-umi-wifi.dts
 M dts/sm8250-xiaomi-umi.dts
 M patches/cs35l41-ignore-pup.py
 M patches/fts-umi.c
 M patches/panel-xiaomi-umi.c
 M patches/power-supply-charging-enabled.py
 M patches/sm8250-dual-cs35l41.py
 M patches/umi-i2c.c
 M power/bq25970_charger.c
 M power/qcom_fg.c
 M power/qcom_pm8150b_charger.c
 M scripts/build.sh
 M scripts/config-only.sh
 M scripts/mk-arch-rootfs.sh
 M scripts/mk-mini-rootfs.sh
 M scripts/mkimage.sh
 M scripts/mkinitramfs.sh
?? code-review/
```

Il tag annotato punta al **commit** `2e174db`, quindi non cattura queste modifiche
non committate: la snapshot è del codice committato, non dello stato sporco.

## Hash e dimensioni — `config/`

Nessun file in `config/` è tracciato come modificato: gli hash sotto corrispondono
allo stato su disco (identico al commit, dato che `config/` non appare in `status`).

| File | Byte | SHA-256 | Ultima modifica |
|---|---:|---|---|
| `umi-cpufreq.config` | 475 | `212C7D1E94C29BB818468C589DBC6872956BC4A4131926DC2FFAF86820B5EA70` | 09/12/2026 14:20:14 |
| `umi-later.config` | 2392 | `9D4081D562F01C11CEAE85018AC8AD8E57DFB3CD00EB4B0B1AC637541E33A5C3` | 09/12/2026 14:20:14 |
| `umi.config` | 19953 | `15DD180858A70E6A1DBD580ADECC842170F33F376E61F709AC1BED5712DF60AF` | 09/12/2026 14:20:14 |

## Hash e dimensioni — `out/`

**`out/` assente**: nessun artefatto di build presente in questa copia del repo.
Non ci sono kernel, moduli o immagini da hashes. Coerente con il vincolo di non
eseguire build in questa sessione.

## Working tree WSL

Comando eseguito: `wsl -l -v` e, per ogni distro, la scansione di
`/home/*/umi-mainline-arch`, `/root/umi-mainline-arch`, `/srv/*/umi-mainline-arch`.

Esito: **WSL non risponde**. Output:

```
Accesso negato.
Codice errore: Wsl/E_ACCESSDENIED
```

Nessuna distro elencata, nessun albero trovato. La ricerca dei working tree WSL
(attesa la distro `umi` usata per le build del kernel) resta **non verificata**.

## Cosa manca dal repo / da GitHub

1. Il tag `ultima-funzionante-20261209` è solo locale: **manca su GitHub**.
2. Le 21 modifiche non committate e `code-review/` non sono in nessuna snapshot.
3. `out/` assente: nessun artefatto binario archiviato.
4. Verifica WSL non eseguibile in questa sessione.
5. Non è stato possibile confermare lo stato del remote via `ls-remote` per lo
   stesso problema di credenziali.

## Comandi esatti per verificare / ricostruire / recuperare

Verifica dello stato locale e del tag:

```powershell
git -C C:\dev\relay-demo\umi-mainline-arch rev-parse HEAD
git -C C:\dev\relay-demo\umi-mainline-arch rev-parse --short HEAD
git -C C:\dev\relay-demo\umi-mainline-arch status --porcelain
git -C C:\dev\relay-demo\umi-mainline-arch tag -n1 -l ultima-funzionante-20261209
git -C C:\dev\relay-demo\umi-mainline-arch cat-file -t ultima-funzionante-20261209
```

Push del tag quando le credenziali HTTPS sono disponibili (es. `gh auth login`,
credential manager, oppure PAT via `GIT_ASKPASS`; non mettere il token in chiaro):

```powershell
git -C C:\dev\relay-demo\umi-mainline-arch push origin ultima-funzionante-20261209
git -C C:\dev\relay-demo\umi-mainline-arch ls-remote --tags origin ultima-funzionante-20261209
```

Ricostruire il contenuto del commit in una directory pulita:

```powershell
git clone https://github.com/raizer88/umi-mainline-arch.git C:\dev\relay-demo\umi-verify
git -C C:\dev\relay-demo\umi-verify checkout 2e174db4807373efb77ff0b26d37d64dabd5621d
git -C C:\dev\relay-demo\umi-verify rev-parse HEAD
```

Confrontare gli hash di `config/` con quelli sopra:

```powershell
Get-ChildItem C:\dev\relay-demo\umi-verify\config -File |
  ForEach-Object { "CONFIG {0} {1} {2}" -f $_.Name,$_.Length,(Get-FileHash $_.FullName -Algorithm SHA256).Hash }
```

Recuperare lo stato sporco attuale (senza committare) in un archivio, per non
perderlo prima di un eventuale reset:

```powershell
git -C C:\dev\relay-demo\umi-mainline-arch diff > C:\dev\relay-demo\umi-mainline-arch\snapshots\wip-20261209.diff
git -C C:\dev\relay-demo\umi-mainline-arch status --porcelain > C:\dev\relay-demo\umi-mainline-arch\snapshots\wip-20261209.status
```

Ricreare il tag se necessario (identità presa dal commit, senza toccare la config git):

```powershell
$repo='C:\dev\relay-demo\umi-mainline-arch'
$n=(git -C $repo log -1 --format=%an); $e=(git -C $repo log -1 --format=%ae)
git -C $repo -c user.name="$n" -c user.email="$e" tag -a ultima-funzionante-20261209 -m "stack verificato funzionante sul Mi 10 umi prima del giro di fix del 09/12/2026"
```

Verifica dei working tree WSL (da eseguire quando WSL è accessibile):

```powershell
wsl -l -v
wsl -d umi -u root -- sh -lc 'for p in /home/*/umi-mainline-arch /root/umi-mainline-arch /srv/*/umi-mainline-arch; do [ -d "$p" ] && { echo TREE $p; git -C "$p" rev-parse --short HEAD; git -C "$p" status --porcelain | wc -l; }; done'
```

## Vincoli rispettati

- Nessuna build, nessun comando `adb`, nessuna operazione sul telefono.
- Nessuna modifica a codice o configurazioni del repo: l'unico file scritto è questo
  snapshot (più la directory `snapshots/`).
- Nessun `push` forzato, nessun tentativo ripetuto dopo l'errore di credenziali.
