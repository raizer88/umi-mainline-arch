# Charge control without `charge_control_end_threshold`

The stock `power_supply` class on this kernel does not expose
`charge_control_end_threshold`, and on some units `/sys/class/power_supply/battery/*`
is empty. The active charger is `pm8150b` (`bq2597x` may probe as
`Standalone`/`Part Num:0` and is not the main charger), and on the field unit
`pm8150b_charger/charging_enabled` is writable.

So the charge policy of a unit that sits on a charger 24/7 is software. This page
records what was measured, the policy that follows from it, and how to verify it.

## Measurements (field unit, 2026-11-24)

| Action | Average current | PMIC temp |
|---|---|---|
| `current_max=500 mA` (default) | −666 mA | 46 °C |
| `current_max=100 mA`, rewritten every 2 s | −696 mA | 46 °C |
| `charging_enabled` on 15 s / off 30 s | **−239 mA** | **43 °C** |

Two conclusions, both measured rather than assumed:

1. **Current limiting does not work.** The value lands in
   `USBIN_CURRENT_LIMIT_CFG`, but the PMIC's AICL recomputes it, and below
   ~500 mA charging stops entirely instead of slowing down.
2. **A duty cycle on `charging_enabled` works.** It lowers both the average
   current and the temperature.

## Policy: three bands

`deploy/umi-charge-trickle`, installed as `/usr/local/sbin/umi-charge-trickle`
and run by `deploy/umi-charge-trickle.timer`:

| Capacity | Charging | Why |
|---|---|---|
| ≥ 90 % | always off | no stress at the top of the range |
| < 70 % | always on | recover quickly when it matters |
| 70–90 % | 10 s on / 60 s period (~17 %) | the unit spends most of its life here: hold it steady without thermal peaks |

**Why not a single threshold at 80 %.** That was tried first and measured to be
the wrong shape: the unit stopped at 80–83 % with charging **always off**, running
on VBUS. The dead band plus duty cycle replaces the cut-off instead of moving it.

The cycle phase is derived from the clock (`epoch % PERIOD`), so the script is
idempotent and stateless: a delayed, coalesced or missed timer run does not change
the behaviour. The only state is `/run/umi-charge-trickle.err`, used to log an
error **once** instead of every 2 s; it is tmpfs and disappears at boot.

The timer fires every 2 s. A 5 s tick would give the same 10 s/60 s cycle with 12
times fewer activations but more jitter; 2 s is what the current measurements were
taken with, so it stays until someone re-measures 5 s.

## Install

```sh
install -m755 deploy/umi-charge-trickle          /usr/local/sbin/umi-charge-trickle
install -m644 deploy/umi-charge-trickle.service  /etc/systemd/system/
install -m644 deploy/umi-charge-trickle.timer    /etc/systemd/system/
systemctl daemon-reload
systemctl enable --now umi-charge-trickle.timer
```

`install -m755` matters: the checked-out scripts are mode 644, and `ExecStart`
then fails with `203/EXEC` and no useful log (see `SYSTEM-INTEGRATION.md` §3).

**Never install this next to `umi-charge-limit`.** Both write the same sysfs
attribute with different thresholds and intervals, and the last writer wins. The
former 80/70 units were removed from the repository (they remain in git history).

## Verify

```sh
systemctl list-timers 'umi-charge*'
journalctl -t umi-charge-trickle -n 20
cat /sys/class/power_supply/qcom-battery/capacity
cat /sys/class/power_supply/pm8150b_charger/charging_enabled
```

A healthy unit alternates `charging_enabled` 0/1 while the capacity sits between
70 and 90, and logs one line per transition. Watch the capacity for 2–3 hours and
the PMIC temperature at the same time; anything else is not a verification.

## Failure modes

- **Wrong sysfs names.** `qcom-battery` and `pm8150b_charger` are per-unit. A
  renamed node makes the script log `ERRORE: ... non scrivibile/leggibile` once
  and then do nothing — which is exactly why the logging exists: without it the
  unit would float at 100 % unnoticed.
- **Write refused** (permissions, driver state): same, `ERRORE: scrittura su ...
  fallita`, once per condition.
- **Not a health guarantee.** Holding ~90 % is a **mitigation**, not elimination:
  the swelling risk of a 24/7 charge is reduced, not removed. Anyone reading this
  must not downgrade it to "fixed".
