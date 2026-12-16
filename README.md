<div align="center">

<img src="assets/banner.svg" alt="4-bit CPU built from 74HC logic, plays Pong" width="100%"/>

<br/>

![Datapath](https://img.shields.io/badge/datapath-4--bit-5fd4b0?style=for-the-badge&labelColor=0f2f23)
![Instruction](https://img.shields.io/badge/instruction-8--bit-d49a52?style=for-the-badge&labelColor=0f2f23)
![Microcode](https://img.shields.io/badge/microcode-2--cycle-ff4d3d?style=for-the-badge&labelColor=0f2f23)
![Logic](https://img.shields.io/badge/logic-74HC%20CMOS-eef2e6?style=for-the-badge&labelColor=0f2f23)
![Team](https://img.shields.io/badge/team-9%20engineers-9fb8aa?style=for-the-badge&labelColor=0f2f23)

**A processor built from discrete 74HC chips. It runs the whole Pong game, and a separate ATmega328P just draws what the CPU tells it.**

[Architecture](#architecture) · [Instruction cycle](#instruction-cycle) · [Net names](#global-net-names) · [Circuits](#the-six-circuits) · [ISA](#instruction-set) · [Timing](#clock-and-timing) · [BOM](#bill-of-materials)

</div>

---

## What this is

A custom 4-bit CPU made from 74HC-series CMOS chips, on a custom PCB. It plays 16×16 Pong (coordinates `0–15`).

- **The CPU does all the game work:** physics, boundary checks, velocity updates and player input.
- **The ATmega328P-PU is only a display controller.** It reads four 4-bit output latches (`OUT0`–`OUT3`) over one shared 4-bit bus and draws the frame. It runs no game logic.
- **Nine engineers** build six simulation subcircuits in parallel, then merge them into one master schematic.

| Latch | Holds |
|:--:|:--|
| `OUT0` | Ball X |
| `OUT1` | Ball Y |
| `OUT2` | Left paddle |
| `OUT3` | Right paddle |

---

## Architecture

<div align="center">
<img src="assets/architecture.svg" alt="Animated block diagram of the six subcircuits" width="100%"/>
</div>

<br/>

| # | Module | Main parts | Sim file |
|:--:|:--|:--|:--|
| 1 | Program counter and relative jump adder | 2× 74HC161, 2× 74HC283 | `01_PC_and_Branch.pdsprj` |
| 2 | Program ROM and instruction register | AT28C64B, 2× 74HC173 | `02_Fetch_and_IR.pdsprj` |
| 3 | ALU, accumulator and flags | 74HC283, 86, 08, 32, 153, 157, 173, 74 | `03_ALU_and_Flags.pdsprj` |
| 4 | Data memory and B-bus mux | 62256 SRAM, 74HC245, 2× 74HC153 | `04_Memory_and_BBus.pdsprj` |
| 5 | Microcode control and dual-mode clock | 2× AT28C64B, 74HC74, NE555, 74HC14 | `05_Control_Unit_and_Clock.pdsprj` |
| 6 | I/O latches and ATmega video interface | 4× 74HC173, 74HC139, ATmega328P | `06_IO_and_ATmega_Video.pdsprj` |

---

## Instruction cycle

Every instruction takes exactly **two clocks**. A one-bit step counter (`STEP`) tells the microcode ROMs which phase the CPU is in.

<div align="center">
<img src="assets/cycle.svg" alt="Animated T0 fetch and T1 execute timing" width="100%"/>
</div>

<br/>

- **T0 (fetch, `STEP = 0`):** `IR ← ROM[PC]` and `PC ← PC + 1`. The control word is always `0x0005`.
- **T1 (execute, `STEP = 1`):** the microcode ROMs look up the control word from the opcode `IR[7:4]`, `FLAG_Z` and `FLAG_C`.

The microcode address bus is the same on both EEPROMs:

| `A6` | `A5` | `A4` | `A3` | `A2` | `A1` | `A0` |
|:--:|:--:|:--:|:--:|:--:|:--:|:--:|
| `IR7` | `IR6` | `IR5` | `IR4` | `FLAG_C` | `FLAG_Z` | `STEP` |

---

## Global net names

> **Rule:** every circuit file must use these exact labels, or the six subcircuits will not merge cleanly.

| Category | Nets | From | To |
|:--|:--|:--:|:--|
| Clock and reset | `CLK`, `~RESET` | C5 | every sequential IC |
| Program address | `PC0`..`PC7` | C1 | ROM `A0–A7` (C2), jump adder |
| Opcode | `IR4`..`IR7` | C2 | microcode `A3–A6` (C5) |
| Operand | `IR0`..`IR3` | C2 | jump adder (C1), SRAM and B-mux (C4), I/O decoder (C6) |
| Accumulator | `ACC_OUT0`..`3` | C3 | ALU A-input, SRAM write buffer (C4), output latches (C6) |
| B-bus and ALU | `B_BUS0`..`3`, `ALU_OUT0`..`3` | C4 / C3 | `B_BUS` feeds ALU B-input; `ALU_OUT` feeds ACC and Z flag |
| Flags | `FLAG_Z`, `FLAG_C` | C3 | microcode `A1`, `A2` (C5) |
| Control, low byte | `PC_CE` `PC_LD` `IR_WE` `ACC_WE` `MEM_WE` `FLAG_WE` `OUT_WE` `HLT` | C5 | all blocks (active-high) |
| Control, high byte | `B_SEL0` `B_SEL1` `ALU_0` `ALU_1` `ALU_2` | C5 | `B_SEL` to C4, `ALU` to C3 |

---

## The six circuits

<details>
<summary><b>Circuit 1 · Program counter and relative jump adder</b></summary>

<br/>

Holds the 8-bit instruction address (`0x00`–`0xFF`). On a taken `JMP`, `JZ` or `JC`, `PC_LD` loads the target `(PC + 1) + SignExtend(IR[3:0])`.

- **74HC161 ×2 (U1 low, U2 high):** tie `CEP` and `CET` of U1 to `PC_CE`. Wire U1 `TC` (pin 15) to U2 `CET` (pin 10), and U2 `CEP` to `PC_CE`. `CLK` goes to pin 2 and `~RESET` to pin 1 (`~MR`) on both.
- **74HC283 ×2 (U3 low, U4 high):** A-inputs take `PC0–PC3` (U3) and `PC4–PC7` (U4). U3 B-inputs take `IR0–IR3`. All four U4 B-inputs take `IR3` (sign extension, giving −8 to +7). U3 `C0` goes to GND and U3 `C4` goes to U4 `C0`. The eight sums feed the parallel inputs `D0–D3` of U1 and U2.
- **74HC04 (1 of 6 gates):** inverts `PC_LD` into active-low `~PE` (pin 9 on both counters). Synchronous load overrides counting.

**Standalone test:** pulse `~RESET` low, then clock 10 times with `PC_CE=1` until `PC = 0x0A`. Set `IR[3:0] = 1110` (−2), set `PC_LD = 1` and pulse `CLK` once. `PC` should read `0x08`.

</details>

<details>
<summary><b>Circuit 2 · Program ROM and instruction register</b></summary>

<br/>

Looks up the instruction at `PC[7:0]` and latches it at the end of T0.

- **AT28C64B (program ROM):** `PC0–PC7` go to `A0–A7`. `A8–A12` connect to a 5-position DIP switch with 10 kΩ pulldowns, which selects one of **32 separate 256-byte programs** (game banks). Tie `~CE` and `~OE` to GND and `~WE` to +5V.
- **74HC173 ×2 (IR low, IR high):** ROM `D0–D3` go to the low register (`IR0–IR3`, operand). ROM `D4–D7` go to the high register (`IR4–IR7`, opcode). Tie `M` and `N` to GND. Drive `~G1` and `~G2` from `~IR_WE`. Drive `MR` from active-high `RESET`.
- **74HC04 (2 gates):** one inverts `IR_WE`, the other inverts `~RESET`.

On the final PCB the ROM sits in a 28-pin **ZIF socket** so programs can be swapped quickly.

</details>

<details>
<summary><b>Circuit 3 · ALU, accumulator and flags</b></summary>

<br/>

Combines `ACC_OUT[3:0]` (input A) with `B_BUS[3:0]` (input B). Latches the result into the accumulator on `ACC_WE`, and updates the Zero and Carry flags on `FLAG_WE`.

- **Add / subtract:** `IS_SUB = ~ALU_2 & ALU_1 & ~ALU_0`. `B_BUS` passes through the 74HC86 XORs with `IS_SUB` into the 74HC283, and `IS_SUB` also drives `C0`. This computes `ACC + (~B) + 1` for subtraction.
- **Logic:** 74HC08 (AND), 74HC32 (OR) and a second 74HC86 (XOR) run in parallel.
- **Result mux:** two 74HC153 choose among Pass-B, Sum, AND and OR (`S0 = ALU_0`, `S1 = ALU_1`). A 74HC157 adds the XOR path, selected by `ALU_2`.
- **Zero flag:** NOR of `ALU_OUT[3:0]` (three 74HC32 gates plus an inverter) into a 74HC74.
- **Carry flag:** 74HC74, gated by `FLAG_WE`.

> **Carry / borrow convention.** The 74HC283 `C4` pin is `1` when there is *no* borrow. The ISA wants `FLAG_C = 1` when `ACC < MEM`, so feed the flag with `C4 ^ IS_SUB`.
>
> - `ADD`: `FLAG_C = C4`, so `1` if the unsigned sum is above 15.
> - `SUB` / `CMP`: `FLAG_C = ~C4`, so `1` if `ACC < MEM[addr]`.

</details>

<details>
<summary><b>Circuit 4 · Data memory and B-bus multiplexer</b></summary>

<br/>

A 16×4 data memory addressed directly by `IR[3:0]`, plus the selector that puts one source on `B_BUS`.

- **HM62256ALP-70G (or MK6264):** `IR0–IR3` to `A0–A3`. Tie `A4–A14` and `~CE` to GND. A 3-pin jumper on pin 26 selects GND (62256) or +5V (6264). `MEM_WE` drives `~OE`, and `~SRAM_WE = ~(MEM_WE & ~CLK)` drives `~WE` so the address is stable before the write pulse.
- **74HC245 (mandatory):** isolates `ACC_OUT` from the bidirectional SRAM I/O pins. `DIR` is tied to +5V and `~OE` is driven by `~MEM_WE`, so `ACC_OUT` reaches the SRAM only during `ST`.
- **74HC153 ×2 (B-bus selector):** `A` = `B_SEL0`, `B` = `B_SEL1`, enables to GND.

| `B_SEL[1:0]` | Source | Used by |
|:--:|:--|:--|
| `00` | `IR0–IR3` (immediate) | `LDI` |
| `01` | SRAM `I/O0–I/O3` | `LD`, `ADD`, `SUB`, `AND`, `OR`, `XOR`, `CMP` |
| `10` | `IN_DATA0–3` (controller buttons) | `IN` |
| `11` | `0000` | none |

</details>

<details>
<summary><b>Circuit 5 · Microcode control unit and dual-mode clock</b></summary>

<br/>

- **74HC74 (step FF):** `~Q` (pin 6) loops back to `D` (pin 2), so `Q` toggles each clock. `Q` is the `STEP` signal.
- **AT28C64B ×2 (U_MC_LOW, U_MC_HIGH):** share the 7-bit address from the table above. LOW outputs control bits 0–7, HIGH outputs bits 8–15. Tie unused address pins, `~CE` and `~OE` to GND, and `~WE` to +5V.
- **Clock:** an SPDT switch picks either the crystal oscillator (buffered by a 74HC04) or the NE555 / pushbutton clock (debounced by a 74HC14 Schmitt trigger). A 74HC08 gates the result with `~HLT`, so `HLT = 1` freezes the CPU.

</details>

<details>
<summary><b>Circuit 6 · I/O latches and ATmega328P video interface</b></summary>

<br/>

One 74HC139 does two jobs, so no extra multiplexer chips are needed.

- **Half 1 (CPU write decoder):** `1A = IR0`, `1B = IR1`, `~1G = ~OUT_WE`. Outputs drive the clock enables `~G1`, `~G2` of `OUT0`–`OUT3`.
- **Half 2 (ATmega read mux):** `2A = PC4`, `2B = PC5`, `~2G` to GND. Outputs drive the tri-state enables (`M`, `N`) of the four latches.
- **74HC173 ×4:** data inputs all come from `ACC_OUT[0..3]`. Outputs are tied together into `VID_BUS[0..3]`, wired to ATmega `PC0–PC3`. Only one latch drives the bus at a time.
- **ATmega328P-PU (16 MHz):** crystal plus 2× 22 pF caps on pins 9 and 10. Pin 1 has a 10 kΩ pull-up and a reset button. Port C reads the game state, and Port B and Port D stay free for TVout or VGAX video generation.

</details>

---

## Instruction set

### Control word layout (16 bits)

| Byte | Bit 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |
|:--|:--:|:--:|:--:|:--:|:--:|:--:|:--:|:--:|
| **Low** (`U_MC_LOW`) | `HLT` | `OUT_WE` | `FLAG_WE` | `MEM_WE` | `ACC_WE` | `IR_WE` | `PC_LD` | `PC_CE` |
| **High** (`U_MC_HIGH`), bits 15–8 | 0 | 0 | 0 | `ALU_2` | `ALU_1` | `ALU_0` | `B_SEL1` | `B_SEL0` |

### Opcodes defined in the spec

| Opcode | Mnemonic | Step | Operation | Control word |
|:--:|:--|:--:|:--|:--:|
| — | *Fetch* | T0 | `IR ← ROM[PC]; PC ← PC + 1` | `0x0005` |
| `0000` | `NOP` | T1 | no operation | `0x0000` |
| `0001` | `LDI imm` | T1 | `ACC ← IR[3:0]` | `0x0008` |
| `0010` | `LD addr` | T1 | `ACC ← MEM[addr]` | `0x0108` |
| `0011` | `ST addr` | T1 | `MEM[addr] ← ACC` | `0x0010` |
| `0100` | `ADD addr` | T1 | `ACC ← ACC + MEM[addr]` (sets Z, C) | `0x0528` |
| `0101` | `SUB addr` | T1 | `ACC ← ACC − MEM[addr]` (sets Z, C) | `0x0928` |
| `0110` | `AND addr` | T1 | `ACC ← ACC & MEM[addr]` (sets Z, C) | `0x0D28` |
| `0111` | `OR addr` | T1 | `ACC ← ACC \| MEM[addr]` (sets Z, C) | `0x1128` |
| `1000` | `XOR addr` | T1 | `ACC ← ACC ^ MEM[addr]` (sets Z, C) | `0x1528` |

> **Still to document:** the spec also refers to `IN`, `OUT`, `CMP`, `JMP`, `JZ`, `JC` and `HLT` (16 instructions in total). Their opcodes and control words are not in the current spec table, so add them here once they are fixed.

---

## Clock and timing

| Item | Value |
|:--|:--|
| EEPROM (AT28C64B-15) address-to-output | 150 ns |
| SRAM (HM62256ALP-70G) access time | 70 ns |
| Worst-case T1 combinational path | about 177 ns |
| Theoretical ceiling | about 5.65 MHz |
| Safe test clock | **4 MHz** crystal (250 ns period) |
| High-speed characterization | 8 MHz crystal (socketed) |

The crystal footprint uses machined socket pins, so you can swap between 4 MHz and 8 MHz without soldering.

---

## Bill of materials

| Part | Package | Qty | Used in |
|:--|:--:|:--:|:--|
| ATmega328P-PU | DIP-28 | 1 | C6 |
| AT28C64B EEPROM | DIP-28 | 3 | C2 (1), C5 (2) |
| HM62256ALP-70G (or MK6264) | DIP-28 | 1 | C4 |
| 74HC161 | DIP-16 | 2 | C1 |
| 74HC173 | DIP-16 | 7 | C2 (2), C3 (1), C6 (4) |
| 74HC283 | DIP-16 | 3 | C1 (2), C3 (1) |
| 74HC153 | DIP-16 | 4 | C4 (2), C3 (2) |
| 74HC157 | DIP-16 | 1 | C3 |
| 74HC139 | DIP-16 | 1 | C6 |
| 74HC245 | DIP-20 | 1 | C4 |
| 74HC86 | DIP-14 | 2 | C3 |
| 74HC08 | DIP-14 | 2 | C3 (1), C5 (1) |
| 74HC32 | DIP-14 | 2 | C3 |
| 74HC74 | DIP-14 | 2 | C3 (1), C5 (1) |
| 74HC04 | DIP-14 | 1 | shared |
| 74HC14 | DIP-14 | 1 | C5, C6 |
| NE555, L7805CV, DC jack | THT | 1 set | C5 (power and debug clock) |
| Crystals 4 / 8 / 16 MHz | HC-49/S | 3 | CPU clock (4/8), ATmega (16) |
| 100 nF / 22 pF / 10 µF caps | THT | 30 / 4 / 2 | all |
| 10 kΩ SIP-9, 220 Ω SIP-9, 10 kΩ pot | THT | 2 / 4 / 1 | all |
| ZIF-28 + standard sockets | DIP | 32 total | PCB |
| DIP switch, pushbuttons, SPDT, LEDs, video jack | THT | 1 set | UI and debug |

---

## Working on a circuit

1. Pick your circuit and open its `.pdsprj` file (see the [table above](#architecture)).
2. Use only the [global net names](#global-net-names). Do not rename or add aliases.
3. Run the standalone check from your circuit's section and confirm it passes before merging.
4. Add `100 nF` bypass capacitors, one per IC, to the schematic.

---

<div align="center">
<sub>4-bit 74HC CPU and ATmega328P Pong system · hardware microarchitecture and simulation guide</sub>
</div>
