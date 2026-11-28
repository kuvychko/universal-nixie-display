# IN-14 bench tube test — 2026-11-21

Bench tube test from the [assembly checklist](../../hardware/nixie/assembly.md#bench-tube-test-before-stage-2),
before any tube is soldered. HV lab supply (voltage regulated, current limit), wired as on the
board: anode through 12k (as R2n0) to +, cathodes to − in turn; decimal point to − through 150k
(kit, as R2n1 / R2n2).

> [!WARNING]
> High voltage (~175 V), at your own risk. Read the [README safety section](../../README.md#safety-read-this-first).

## Readings (user, 2026-11-21)

Tube 1 (bench numbering; fitted at position N6 on the board, 2026-11-27).

| Quantity | Measured | Acceptance / design |
|---|---|---|
| Digit strike, reliable | **140 V** | ≤ 170 V (IN-14); the board runs at 175 V |
| Every digit 0-9 lights | **Yes** | Glow covers the whole digit |
| Both decimal points light, through 150k | **Yes** | — |
| Decimal point strike | **≈ 138 V** | — |
| Voltage across the 12k, one digit lit, at 175 V | **32 V** | Design ≈ 30 V (2.5 mA) |
| Voltage across the 150k, point alone, at 175 V | **36 V** | ≤ 45 V (≤ 0.3 mA) |
| Voltage across the 12k, digit and point lit together, at 175 V | **34 V** | — |

Derived (calculated from the readings above, not measured):

* Digit current: 32 V / 12k = **2.67 mA**, so the digit maintains ≈ 175 − 32 = **143 V** (data
  sheet typical 145 V). That is 7 % above the summary table's ≤ 2.5 mA, inside page 1's 2-3.5 mA
  for DC operation ([hardware.md](../../docs/hardware.md), IN-14 data). PWM dimming on `DRV_BL`
  lowers the average further.
* Point current alone: 36 V / 150k = **0.24 mA**, within the IN-14's ≤ 0.3 mA (design estimate
  ≈ 0.27 mA). 150k meets the acceptance with the point alone.
* Digit and point together: the 12k carries 34 V / 12k = 2.83 mA, 0.17 mA more than the digit
  alone (32 V). If the digit's current is unchanged, the point takes ≈ 0.17 mA beside a digit, so
  it stays lit (design estimate ≈ 0.09 mA). The voltage across the 150k in this state was not
  read; it would confirm this directly.
* Drop in the 12k anode resistor at 0.24 mA: ≈ 2.9 V, so the lit point maintains
  ≈ 175 − 2.9 − 36 ≈ **136 V** (the design assumed ≈ 131 V from IN-12B figures).

## The other five tubes (user, 2026-11-27)

The five tubes for N1-N5 (the user's tubes 1-5), same setup:

| Quantity | Result |
|---|---|
| Digit strike, reliable | **140 V** each; below that the digits do not light fully |
| Digits and decimal points | All light; bench test passed |

All six tubes pass. Tube 1 above is fitted at N6 (2026-11-27).

## Decision

**150k chosen** for all twelve decimal-point resistors (user, 2026-11-21). The HV setpoint may end
lower than 175 V, chosen at Gate 4 by brightness (user); the trimmer stays unglued until then.

## Still to record

| Quantity | Value |
|---|---|
| Tube 1: voltage across the 150k with a digit also lit (optional, confirms the 0.17 mA) | ___ V |
| Tubes 2-6: voltage across the 12k | not recorded |
