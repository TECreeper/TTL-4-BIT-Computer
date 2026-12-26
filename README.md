<div align="center">

<img src="assets/banner.svg" alt="4-bit CPU built from 74HC logic" width="100%"/>

![Datapath](https://img.shields.io/badge/datapath-4--bit-5fd4b0?style=for-the-badge&labelColor=0f2f23)
![Instruction](https://img.shields.io/badge/instruction-8--bit-d49a52?style=for-the-badge&labelColor=0f2f23)
![Microcode](https://img.shields.io/badge/microcode-2--cycle-ff4d3d?style=for-the-badge&labelColor=0f2f23)
![Logic](https://img.shields.io/badge/logic-74HC%20CMOS-eef2e6?style=for-the-badge&labelColor=0f2f23)
![Boards](https://img.shields.io/badge/PCBs-3-9fb8aa?style=for-the-badge&labelColor=0f2f23)
![Display](https://img.shields.io/badge/display-VGA%20%2B%20LCD-5fd4b0?style=for-the-badge&labelColor=0f2f23)

# 4-bit 74HC Computer

**A programmable processor built from discrete 74HC logic, with a dedicated VGA controller and a CPU-driven character LCD.**

[Architecture](#architecture) · [J1 pinout](#j1-pinout) · [ISA](#instruction-set) · [LCD](#lcd1-interface) · [Programs](#running-programs) · [PCB design](#pcb-design-and-build-status) · [Test plan](#test-plan) · [Sources](#sources)

</div>

---

## What this is

A custom 4-bit computer that executes its own machine code without using a microcontroller as its CPU. Pong is its original application, using a **16 × 16 logical grid** (coordinates 0–15). The CPU performs the game physics, collision checks, velocity updates, and player input handling.

The **ATmega32A** is a dedicated VGA display peripheral: it draws the game state supplied by the 74HC CPU. The processor also supports direct control of an HD44780-compatible character LCD through its existing output signals, allowing text and custom-character animations.

| Specification | Current design |
| --- | --- |
| Datapath / accumulator | 4 bits |
| Instruction format | 8 bits: 4-bit opcode + 4-bit operand |
| Instruction set | 16 opcodes |
| Execution | Two clock cycles per ordinary instruction |
| Program counter | 8 bits, 256 instruction locations per program window |
| Data RAM | 16 × 4-bit logical window in a 6264 SRAM |
| Microcode | Two parallel byte-wide ROMs, 16-bit control word |
| Final nonvolatile memory | 3 × AT28C64 EEPROM |
| Displays | ATmega32A VGA; LCD1 in 4-bit mode |
| Physical assembly | 3 distinct PCBs, shared 40-pin J1 connector |
| Simulation | Proteus 8.13; integrated operation reported successful |

> **Status:** PCB layouts and CAD/CAM exports are available. The latest documented manufacturing baseline is pre-fabrication: final EEPROM migration, outstanding connector connections, and hardware acceptance still need verification. The LCD demos have been checked at instruction/model level.

## Architecture

Three separate 160 × 120 mm PCBs replace the original six-subcircuit development arrangement. The six logical circuits are retained as verification blocks in the [test plan](#test-plan), not as six physical boards.

```mermaid
flowchart TB
    B1["Board 1 · Clock & Control<br/>Microcode, clock, VGA, LCD"]
    J["J1 · 40-pin shared bus<br/>Power, control, flags, IR, ACC, B-bus"]
    B2["Board 2 · ALU<br/>Arithmetic, accumulator, flags"]
    B3["Board 3 · Memory & PC<br/>Program counter, ROM, SRAM, IR, B-mux"]
    B1 --- J
    J --- B2
    J --- B3
    B1 --> VGA["ATmega32A → VGA"]
    B1 --> LCD["LCD1 · 16 × 2"]
```

| Board | Functions | Reported IC count | Proteus file |
| --- | --- | :---: | --- |
| 1 · Clock & Control | Clock, reset, microcode, output decoding, VGA and LCD connections | 15 | `Board1_Clock_Control.pdsprj` |
| 2 · ALU | Arithmetic and logic, accumulator, carry and zero flags | 16 | `Board2_ALU.pdsprj` |
| 3 · Memory & PC | Program counter, relative branches, program ROM, SRAM, IR, operand selection and inputs | 15 | `Board3_Memory_PC.pdsprj` |
| **Total** | | **46** | `MASTERRRRR.pdsprj` (integrated simulation) |

### Board 1 · Clock & Control

The 74HC74 step flip-flop selects fetch or execute. Two byte-wide microcode memories drive the 16-bit control word. An NE555-based adjustable/debug clock and manual stepping support low-speed testing; a crystal-based clock supports faster characterization.

The ATmega32A receives CPU-written game state and generates VGA sync and pixels. It does not execute CPU instructions or game logic. The logical Pong register assignment is:

| Output | Game state |
| --- | --- |
| `OUT0` | Ball X |
| `OUT1` | Ball Y |
| `OUT2` | Left paddle |
| `OUT3` | Right paddle |

Check the final output-latch allocation and ATmega32A GPIO map against the current schematic and firmware; do not reuse the original ATmega328P pin assignments. LCD1 is a separate CPU-driven peripheral described below.

### Board 2 · ALU and flags

The accumulator supplies A, and the four-bit `B_BUS` supplies B. The 74HC283 adder and 74HC86 conditional inversion path implement both addition and subtraction. AND, OR and XOR paths operate in parallel. The 74HC153/74HC157 multiplexer network selects the result, according to the current ALU design.

| `ALU_2:ALU_0` | Operation |
| :---: | --- |
| `000` | Pass B |
| `001` | Add |
| `010` | Subtract / compare |
| `011` | AND |
| `100` | OR |
| `101` | XOR |

- `ACC_WE` enables the accumulator to capture `ALU_OUT[3:0]`.
- `FLAG_WE` enables the carry and zero flags to update; CMP does not modify the accumulator.
- `FLAG_Z` indicates that all four result bits are zero.
- On ADD, `FLAG_C` represents carry-out. On SUB/CMP, it represents unsigned borrow: `FLAG_C = raw carry-out XOR IS_SUB`.

### Board 3 · Memory & PC

Two 74HC161 counters make the 8-bit program counter, and two 74HC283 adders implement relative branches. Two 74HC173 registers latch the instruction. The branch target is the already incremented PC plus a signed four-bit displacement (−8 to +7), with 8-bit wraparound.

The 6264 SRAM is physically 8K × 8; the CPU accesses a 16-address × 4-bit data window. A 74HC245 isolates the SRAM write path, while the 74HC153 B-bus selector chooses the operand source.

| `B_SEL[1:0]` | Source | Instructions |
| :---: | --- | --- |
| `00` | Immediate, `IR[3:0]` | LDI |
| `01` | SRAM low nibble | LD, arithmetic, logic, CMP |
| `10` | Controller input, `IN_DATA0–3` | IN |
| `11` | Zero | Reserved source |

### Simulation memory vs. final hardware

| Role | Proteus simulation | Final hardware target |
| --- | --- | --- |
| Microcode low byte | 2764 EPROM | AT28C64 EEPROM |
| Microcode high byte | 2764 EPROM | AT28C64 EEPROM |
| Program ROM | 2764 EPROM | AT28C64 EEPROM |
| Data RAM | 6264 SRAM | 6264 SRAM |

The **2764 is only a simulation model**, not the intended production part. The current exported boards still reference this model. Pinout, read-enable signals, write-enable state, footprints and exact speed grades must be checked before final fabrication. The CPU addresses 256 bytes per program window; if the higher address lines select banks, the 8K × 8 EEPROM can accommodate 32 such windows. Confirm the actual bank wiring before programming.

## J1 pinout

All three boards use the same 40-pin (2 × 20) J1 connector. This table follows the exported IPC-D-356A netlists; asterisks mark required signals that were unconnected at the **Board 1 J1 pad** in the December baseline.

| Pin | Signal | Pin | Signal |
| :---: | --- | :---: | --- |
| 1 | +5 V | 21 | `ACC_OUT0` |
| 2 | GND | 22 | `ACC_OUT1` |
| 3 | `CLK` | 23 | `ACC_OUT2` |
| 4 | `RESET~` * | 24 | `ACC_OUT3` |
| 5 | `RESET` | 25 | `B_BUS0` |
| 6 | `PC_CE` * | 26 | `B_BUS1` |
| 7 | `PC_LD` * | 27 | `B_BUS2` |
| 8 | `IR_WE` * | 28 | `B_BUS3` |
| 9 | `ACC_WE` | 29 | `IR0` |
| 10 | `MEM_WE` * | 30 | `IR1` |
| 11 | `FLAG_WE` | 31 | `IR2` |
| 12 | `B_SEL0` | 32 | `IR3` |
| 13 | `B_SEL1` | 33 | `IR4` |
| 14 | `ALU_0` | 34 | `IR5` |
| 15 | `ALU_1` | 35 | `IR6` |
| 16 | `ALU_2` | 36 | `IR7` |
| 17 | `FLAG_C` | 37 | GND |
| 18 | `FLAG_Z` | 38 | Reserved / NC |
| 19 | GND | 39 | Reserved / NC |
| 20 | +5 V | 40 | GND |

Five connections require closure by verified routing or documented jumpers: pins 4 (`RESET~`), 6 (`PC_CE`), 7 (`PC_LD`), 8 (`IR_WE`), and 10 (`MEM_WE`). Check the actual PCB revision before adding jumpers. Pin 4 is reset, not a microcode output.

### Global net names

| Signal group | Nets | Function |
| --- | --- | --- |
| Clock and reset | `CLK`, `RESET~`, `RESET` | Shared clock, active-low and active-high reset |
| Program address | `PC0–PC7` | Local program ROM address and branch adder |
| Instruction | `IR0–IR7` | Operand and opcode across J1 |
| Datapath | `ACC_OUT0–3`, `B_BUS0–3` | Accumulator value and selected operand |
| ALU result | `ALU_OUT0–3` | Local accumulator input and zero detection |
| Flags | `FLAG_C`, `FLAG_Z` | ALU → microcode |
| Control | `PC_CE`, `PC_LD`, `IR_WE`, `ACC_WE`, `MEM_WE`, `FLAG_WE` | Clock & Control → other boards |
| Select | `B_SEL0–1`, `ALU_0–2` | Operand and ALU control |
| Local output/clock | `OUT_WE`, `HLT`, `STEP` | Board 1 output strobe, halt and microstep |

Use the actual net labels in the PCB projects. A range in the table denotes individual indexed nets.

## Instruction cycle

<div align="center">
<img src="assets/cycle.svg" alt="T0 fetch and T1 execute timing" width="100%"/>
</div>

Every ordinary instruction takes two clocks.

- **T0 (fetch, `STEP = 0`):** `IR ← ROM[PC]` and `PC ← PC + 1`. Control word = `0x0005`.
- **T1 (execute, `STEP = 1`):** opcode and flags select the control word. The selected registers, RAM, flags or outputs update. The CPU returns to fetch unless halted.

Both microcode memories share a seven-bit address:

| A6 | A5 | A4 | A3 | A2 | A1 | A0 |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| IR7 | IR6 | IR5 | IR4 | FLAG_C | FLAG_Z | STEP |

```text
address = (opcode × 8) + (FLAG_C × 4) + (FLAG_Z × 2) + STEP
control_word = (mc_high[address] << 8) | mc_low[address]
```

The two microcode HEX files cover all 128 reachable addresses (0x00–0x7F). Confirm the unused upper ROM address inputs are fixed appropriately in the final hardware.

| Byte | Bit 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Low (bits 7–0) | HLT | OUT_WE | FLAG_WE | MEM_WE | ACC_WE | IR_WE | PC_LD | PC_CE |
| High (bits 15–8) | 0 | 0 | 0 | ALU_2 | ALU_1 | ALU_0 | B_SEL1 | B_SEL0 |

## Instruction set

Each instruction byte consists of opcode `IR[7:4]` and operand `IR[3:0]`. The operand is interpreted as an immediate value, RAM address, output port or signed relative branch offset.

| Opcode | Mnemonic | Execute-stage operation | T1 word |
| :---: | --- | --- | :---: |
| `0000` | NOP | No operation | `0x0000` |
| `0001` | LDI imm | ACC ← imm | `0x0008` |
| `0010` | LD addr | ACC ← RAM[addr] | `0x0108` |
| `0011` | ST addr | RAM[addr] ← ACC | `0x0010` |
| `0100` | ADD addr | ACC ← ACC + RAM[addr]; update flags | `0x0528` |
| `0101` | SUB addr | ACC ← ACC − RAM[addr]; update flags | `0x0928` |
| `0110` | AND addr | ACC ← ACC AND RAM[addr]; update flags | `0x0D28` |
| `0111` | OR addr | ACC ← ACC OR RAM[addr]; update flags | `0x1128` |
| `1000` | XOR addr | ACC ← ACC XOR RAM[addr]; update flags | `0x1528` |
| `1001` | CMP addr | Update flags from ACC − RAM[addr]; leave ACC unchanged | `0x0920` |
| `1010` | JMP rel | Take relative branch | `0x0002` |
| `1011` | JZ rel | Branch when FLAG_Z = 1 | `0x0002` (taken) |
| `1100` | JC rel | Branch when FLAG_C = 1 | `0x0002` (taken) |
| `1101` | IN | ACC ← controller input | `0x0208` |
| `1110` | OUT port | Write ACC to selected output / assert OUT_WE | `0x0040` |
| `1111` | HLT | Halt CPU clock until reset | `0x0080` |

An untaken JZ or JC uses `0x0000`. All opcodes use the same fetch word. The table is checked against the supplied `mc_low.hex` and `mc_high.hex` images; it describes the microcode, not a complete physical timing validation.

## LCD1 interface

The Clock & Control board includes LCD1, an HD44780-compatible 16 × 2 character LCD interface. Its December netlist uses the instruction operand bit as the register select and the microcode output strobe as Enable. It does **not** require separate output latches for LCD data and control.

| LCD pin | Function | CPU connection |
| :---: | --- | --- |
| 1 | VSS | GND |
| 2 | VDD | +5 V |
| 3 | VO / contrast | NC in the exported baseline; provide contrast control as required by the module |
| 4 | RS | `IR0` |
| 5 | R/W | GND (write only) |
| 6 | E | `OUT_WE` |
| 7–10 | D0–D3 | Unused in 4-bit mode |
| 11 | D4 | `ACC_OUT0` |
| 12 | D5 | `ACC_OUT1` |
| 13 | D6 | `ACC_OUT2` |
| 14 | D7 | `ACC_OUT3` |

A program sends one nibble with LDI followed by OUT: `OUT 0` writes a command nibble and `OUT 1` writes a data nibble. Once initialized in 4-bit mode, send the high nibble first.

Example: write ASCII `H` (0x48) after LCD initialization:

```asm
LDI 0x4
OUT 1
LDI 0x8
OUT 1
```

Machine bytes: `14 E1 18 E1`.

> Verify contrast, data setup/hold, and clean Enable strobes on the actual revision. Raw microcode glitches are not necessarily fixed by lowering the clock. LCD writes may also alter VGA-side output registers because they use the same OUT control path.

## Running programs

Open `MASTERRRRR.pdsprj` in Proteus 8.13 for the integrated simulation, or use the board-specific project for local testing.

1. Load `mc_low.hex` into the low-byte microcode memory and `mc_high.hex` into the high-byte microcode memory.
2. Load the selected application HEX into **program ROM**, not the microcode ROMs.
3. Choose the correct program-bank address; the LCD demo images start at address 0x0000. Keep other programs intact in separate images or banks.
4. Select the application clock, reset the CPU, then run. Ensure the LCD has stable power before starting LCD programs.

| Application | Program files | Behavior / status |
| --- | --- | --- |
| Pong | Original project program | CPU game logic; ATmega32A renders VGA; integrated operation reported in simulation |
| Hello Dr Helmi | `hello-dr-helmi-lcd1-100hz.asm`, `hello-dr-helmi-lcd1-100hz.hex` | 89 bytes; initializes LCD, prints text, halts nominally after 1.78 s |
| Dancing figure | `dancing-figure-lcd1-100hz.asm`, `dancing-figure-lcd1-100hz.hex` | 181 active bytes in a 256-byte image; three CGRAM poses; repeating 0.98 s cycle |

The LCD demos are authored for the **100 Hz CPU clock** (50 ordinary instructions/s; 20 ms per instruction). The dancing demo displays the first figure after about 2.82 s and loops indefinitely. Both demos were checked with an instruction-level LCD model, not verified on assembled hardware or in Proteus.

File names identify the project artifacts and demo files; their final repository directories should match where the team places them.

## Clock and timing

| Clock option | Purpose |
| --- | --- |
| Manual step | Observe fetch/execute and debug individual signals |
| 100 Hz | LCD text and animation demos |
| 4 MHz crystal | Initial fast-clock characterization target (250 ns period) |
| 8 MHz crystal | Experimental characterization target (125 ns period) |

Neither 4 MHz nor 8 MHz is a measured hardware operating frequency. Actual limits depend on the selected EEPROM/SRAM speed grades, propagation delay, setup/hold, fanout and interboard wiring. The earlier simplified 5.65 MHz estimate is not a validated limit.

## PCB design and build status

| Parameter | Current baseline |
| --- | --- |
| Separate PCBs | Clock & Control, ALU, Memory & PC |
| Board dimensions | 160 × 120 mm each |
| Material / layers | Two-layer FR-4 |
| Power distribution | Top VCC plane, bottom GND plane; common 5 V rails |
| Main trace widths | 0.381 mm signal, 0.762 mm power; some 0.254 mm apertures |
| Mounting | Four corner mounting holes per board |
| Decoupling | 100 nF local bypass per IC |
| J1 | Same 40-pin connector on all boards |

| CAD/CAM archive | Documented routing state |
| --- | --- |
| `Board1_Clock_Control - CADCAM.ZIP` | Five J1 connections require verified closure |
| `Board2_ALU - CADCAM.ZIP` | Fully routed (reported) |
| `Board3_Memory_PC - CADCAM.ZIP` | Fully routed (reported) |

The exports contain top and bottom copper, solder masks, top silkscreen, plated drill data, IPC netlists and manufacturing notes. All three were reported to pass DRC. Rerun design checks on the final revision; DRC does not establish functional correctness.

### Key hardware and BOM

This is a functional component summary, not a procurement-ready count table. The exact component quantities and packages must be taken from the final three-board BOM.

| Device | Role | Board(s) |
| --- | --- | --- |
| ATmega32A | VGA video generation | 1 |
| AT28C64 × 3 | Two microcode EEPROMs, one program EEPROM | 1, 3 |
| 6264 SRAM × 1 | Data memory | 3 |
| 74HC161 × 2 | 8-bit program counter | 3 |
| 74HC283 × 3 | ALU adder and relative branch adder | 2, 3 |
| 74HC173 | Registers and accumulator | 1, 2, 3 |
| 74HC153, 74HC157 | Operand, ALU and flag-selection multiplexers | 2, 3 |
| 74HC139 | Output decoding | 1 |
| 74HC245 | SRAM bus isolation | 3 |
| 74HC86, 74HC08, 74HC32 | Arithmetic and Boolean logic | As required |
| 74HC74, 74HC04, 74HC14 | Sequencing, storage, inversion and clock conditioning | As required |
| NE555, crystals, switches | Clock and debug | 1 |
| HD44780-compatible LCD1, VGA connector | Displays and interfaces | 1 |
| J1 headers, sockets, passives and capacitors | Interconnection and assembly | All |

The system requires regulated 5 V. A 2S2P Li-ion pack with a buck converter is a proposed portable-power option, not a verified part of the current PCB assembly.

### Release checklist

- [ ] Verify exact AT28C64 variants and footprints, including read-mode enable and write-protection connections.
- [ ] Verify the five Board 1 J1 connections; close missing nets if still present.
- [ ] Resolve LCD contrast and confirm final ATmega32A VGA pin mapping.
- [ ] Re-run ERC/DRC and compare interboard netlists.
- [ ] Regenerate Gerbers, drill files and BOM for the same revision.
- [ ] Complete physical assembly, rail checks, functional bring-up and timing characterization.

## Test plan

The original six logical circuits are now test modules within the three-board architecture.

| Test module | PCB | Minimum acceptance check |
| --- | :---: | --- |
| 1. Program counter and branch adder | 3 | Reset PC to zero; increment to 0x0A; apply −2 to the current PC in execute and verify 0x08 |
| 2. Program ROM and IR | 3 | Fetch known bytes; confirm opcode and operand are latched in T0 |
| 3. ALU, ACC and flags | 2 | Verify pass, arithmetic and all logic operations; check carry/borrow, zero and CMP preserving ACC |
| 4. SRAM and B-bus | 3 | Read/write all 16 logical addresses; test all operand sources and ensure no bus contention |
| 5. Microcode, clock and reset | 1 | Verify T0/T1, all 16 instruction control words, conditional branch states, halt and reset |
| 6. I/O, VGA and LCD | 1 | Check output-register decoding, VGA state rendering, LCD nibble writes, text and looping animation |

For physical bring-up, inspect the board revisions and J1 orientation, check continuity and supply rails, and power/test one board at a time with current limiting. Join the boards only when the individual checks pass. Record the test program, measured results and waveforms; distinguish simulation results from physical hardware acceptance.

## Sources

### Project records

- [TTL-4-BIT-Computer — GitHub repository](https://github.com/TECreeper/TTL-4-BIT-Computer)
- Current-build engineering specification (December 2026, Rev. 1.0).
- Three board-specific Proteus projects and CAD/CAM exports, including their IPC-D-356A netlists.
- `CPU_Microcode_Table.xlsx`, `mc_low.hex`, `mc_high.hex`, and the LCD1 assembly programs.

### IC datasheets

Use the manufacturer's datasheet for the exact purchased vendor, package and speed grade. These are device-family references, not a claim that all suffixes are interchangeable.

- Microchip: [AT28C64B parallel EEPROM](https://www.microchip.com/en-us/product/AT28C64B), [ATmega32A](https://www.microchip.com/en-us/product/ATmega32A).
- Texas Instruments: [74HC161](https://www.ti.com/product/CD74HC161), [74HC283](https://www.ti.com/product/CD74HC283), [74HC157](https://www.ti.com/product/CD74HC157), [74HC245](https://www.ti.com/product/CD74HC245), [74HC139](https://www.ti.com/product/CD74HC139), [NE555](https://www.ti.com/product/NE555).
- Nexperia: [74HC173](https://www.nexperia.com/products/analog-logic-ics/logic/flip-flops-latches-registers-counters-dividers/d-type-flip-flops/serie/74hc173-74hct173/), [74HC153](https://www.nexperia.com/products/analog-logic-ics/logic/decoders-and-demultiplexers-digital-multiplexers/digital-multiplexers/serie/74hc153-74hct153).
- Hitachi: [HD44780U LCD controller datasheet](https://www.sparkfun.com/datasheets/LCD/HD44780.pdf).
- Alliance Memory: [AS6C6264 datasheet](https://www.alliancememory.com/wp-content/uploads/Alliance-Memory_64K_AS6C6264v2.0July2017.pdf) (representative 6264-family reference; confirm actual part).
- Attach datasheets for the exact remaining selected logic/clock components and purchased SRAM to the production BOM.

---

<div align="center">
<sub>4-bit 74HC Computer · Three-board architecture · VGA and LCD · Current-build documentation</sub>
</div>
