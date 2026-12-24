# Vehicle data

What the readings mean, and how to look at a recorded session on the computer. See [engine data](engine-data.md) for how the app reads the car.

## Inspect a recorded session

Use a CSV recording of one session in the format below. The app itself does not record. Keep the file outside this repository. Timestamps must be in ascending order.

```text
time_ms,signal,value,unit,source,quality
```

```sh
make snapshot LOG="/path/to/session.csv"
open out/snapshot.html
open out/snapshot-f.html
```

The host tool renders the last instant of the session and the maxima across valid log entries. Signals missing from the log show as `--`. The optional offline identity filter covers RPM, coolant, oil, intake, exhaust and boost, and its controller decides whether the pages are those of a diesel, a petrol turbo or a naturally aspirated petrol engine, as in the app. Without it the pages are those of a diesel. Additional readings come from the recorded signal IDs and units, without inferring support from a chassis or family. It uses the same C code as the app. Only open the output after a successful run. The snapshot is separate from preview artifacts uploaded by CI.

| Reading | Export signal | Input units |
| --- | --- | --- |
| RPM | 0 | rpm, 1/min or U/min |
| Coolant | 1 | C or °C |
| Oil | 2 | C or °C |
| Intake air | 9 | C or °C |
| Exhaust gas | 12 | C or °C |
| Relative boost | 32 | bar, hPa or mbar |
| Manifold and ambient pressures | 3 and 4 | hPa or mbar |
| Torque and estimated power | 5, 33 | Nm and kW. Power can also be calculated from RPM and torque within 200 ms from one source. |
| Target manifold pressure, rail and target rail pressure, airflow, injection, pedal | 6–8, 10–11, 19 | hPa, bar, bar, g/s, mg/ciclo, % |
| DPF | 13–18 | C, hPa, g, g, unitless 0/1, km |
| Cylinder corrections | 20–25 | mg/ciclo or mg/cyc |
| Ignition, lambda, throttle, wastegate, fuel supply | 26–31 | deg, unitless, unitless, %, %, bar |
| Battery voltage and gearbox temperature | No verified mapping | Not in the app |
| Filtered and raw DPF pressure difference | 34–35 | Ignored: the app accepts signals 0–31 only |

Absolute manifold pressure and target pressure are not relative boost. Pressure is rounded to 0.01 bar. Temperatures are rounded to whole Celsius degrees before unit conversion. An empty reading or nonpositive quality invalidates its signal. At the end of a recording, RPM, manifold pressure and boost expire after two seconds. Temperature and atmospheric readings expire after five seconds. The app keeps readings longer. Confirm unit strings, quality codes and timestamps with a real export before relying on it.

## Engine coverage

The offline catalog includes 59 KWP and 19 UDS identities of selected primary engine controllers at address 12 hex. A matching entry is a candidate for evaluation. It does not establish that the vehicle has CIC High, the correct CFW runtime, a working diagnostic route or every listed sensor.

| Candidate groups | Potential dashboard readings from recorded data |
| --- | --- |
| M47 TU2, M57 including M57N2 and M57TUE2US, N47, N57 | RPM, coolant, oil, intake, exhaust temperature and relative boost |
| N13, N20, N54 with MSD87, N55 | RPM, coolant, oil, intake and relative boost |
| N43, N46, N51, N52, shared N53/N54 MSD80, selected N63 and S63 | RPM, coolant, oil and intake |
| S65 with MSS60 | RPM, oil and intake |

Availability depends on individual recordings. Relative boost uses signal 32 when available. Otherwise it subtracts fresh atmospheric pressure from fresh manifold pressure with a matching, nonempty source tag. The catalog treats pressure coverage as a candidate only when a turbo profile has manifold and atmospheric pressure signals. Shared N53/N54 controllers use the smaller common set. Manifold pressure alone never fills the boost gauge. Gearbox temperature and battery voltage need independent sources, and the app has no sensor for them.

### Selecting a controller

Use `make engines` to see exact identifiers. Chassis and engine badges do not determine the selection. Supply hex strings with leading zeros from a diagnostic report. Use the four-digit variant and four-digit diagnostic index for KWP. For UDS supply the six-digit F150 index and omit the variant.

```sh
# M57N2 example
make identify PROTOCOL=KWP ADDRESS=12 VARIANT=4C53 INDEX=0012
# N57 example
make identify PROTOCOL=KWP ADDRESS=12 VARIANT=5744 INDEX=0010
# N55 example
make identify PROTOCOL=UDS ADDRESS=12 INDEX=0F13F0
make snapshot LOG="/path/to/n55.csv" PROTOCOL=UDS ADDRESS=12 INDEX=0F13F0
```

When provided, the identity filters the recording and appears in the snapshot header as its candidate family and ECU. CSV files do not establish the controller identity. Select the matching one yourself. Unknown or incomplete identities stop the import. With all identity arguments omitted the reader accepts any mapped signal in the recording.
