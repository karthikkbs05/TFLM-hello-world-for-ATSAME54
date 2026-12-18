# TFLM hello_world on SAM E54 Xplained Pro

Runs the TensorFlow Lite Micro `hello_world` sine model on an ATSAME54P20A (Cortex-M4F), built as a CMSIS-Toolbox csolution. The firmware feeds 21 values of x (0 to 2π) through the model, prints the results over UART and stores them in arrays you can read in the debugger.

**To understand how it works** (training, `.tflite`, C array, Flash/RAM, interpreter, tensor arena, `Invoke()`), open [`docs/tflm_pipeline.html`](docs/tflm_pipeline.html) in a browser. It is interactive and works offline.

## Requirements

- SAM E54 Xplained Pro, USB cable on the **DEBUG USB** port
- VS Code with the *Arm CMSIS Solution* extension (provides `cbuild`, `csolution`, pyOCD)
- Tools via vcpkg: `cmake`, `ninja`, Arm Compiler 6 (`armclang` 6.24, needs a licence)
- Pack: `Microchip::SAME54_DFP@3.12.283` (installed on first build)
- Python 3, `git`, `curl`

## 1. Get the sources

```bash
# this project
git clone https://github.com/karthikkbs05/TFLM-hello-world-for-ATSAME54.git hello_world_tflm
# TFLM (the hello_world example and the library come from here)
git clone https://github.com/tensorflow/tflite-micro.git
git -C tflite-micro checkout 0afb6241d6e1e08e2f09efc4db2ba9eda538794c   # version this project was built with
# FlatBuffers v25.9.23 (TFLM dependency)
curl -L -o flatbuffers.tgz https://github.com/google/flatbuffers/archive/refs/tags/v25.9.23.tar.gz
# sha256 should be 9102253214dea6ae10c2ac966ea1ed2155d22202390b532d1dea64935c518ada
```

## 2. Copy the TFLM sources into the project

```bash
cd hello_world_tflm
python tools/gather_tflm.py ../tflite-micro ../flatbuffers.tgz Project/tflm
```

This copies only what a bare-metal build needs (145 `.cc` files plus headers) into `Project/tflm/`. That folder is git-ignored and `Project.cproject.yml` lists its files explicitly, so use the commit above or the file list may not match.

The model is already in `Project/model_data.cc`. It is the repo's `hello_world_float.tflite` converted to a C array.

## 3. Build

In VS Code open the folder, select target `ATSAME54P20A`, then run the **CMSIS Build** task. Or from a terminal with the tools on `PATH`:

```bash
cbuild hello_world_tflm.csolution.yml --context .Debug+ATSAME54P20A --update-rte
```

Expected size: about `Code=51908 RO-data=15400 ZI-data=20260`. The first build takes a few minutes.

## 4. Flash and run

Use the **CMSIS Load** and **CMSIS Run** tasks, or:

```bash
pyocd flash -t atsame54p20a out/Project/ATSAME54P20A/Debug/Project.hex
```

## 5. What you should see

**LED (PC18, yellow):**

| Pattern | Meaning |
|---|---|
| 3 blinks after reset | Firmware is running |
| 2 more blinks | Model loaded, `AllocateTensors()` succeeded |
| One toggle per inference | Inference loop running |
| Fast continuous blinking | `AllocateTensors()` failed |

**UART:** open the board's virtual COM port at **115200 8N1** and **enable DTR** (the EDBG keeps the line high-impedance without it). Pins are SERCOM2: PB25 TX, PB24 RX. Output (values are ×1000):

```
TFLM hello_world on SAME54 started
Arena used: ... bytes
x=0 y=26 sin=0 (x1000)
x=314 y=291 sin=309 (x1000)
...
```

**Debugger:** break on `++g_done;` in `Project/main.cpp`, or let it run, and add these to Watch:

| Variable | Contents |
|---|---|
| `g_x[21]` | input x |
| `g_y_model[21]` | model output |
| `g_y_true[21]` | `sinf(x)` |
| `g_done` | completed passes |

With the bundled model the mean absolute error is about **0.0125** (worst case about 0.039 at x = 2π).

## Use your own trained model

```bash
cd tflite-micro/tensorflow/lite/micro/examples/hello_world
pip install tensorflow numpy
python train.py --save_tf_model --save_dir=/tmp/model_created
cd ../../../../../../hello_world_tflm
python tools/tflite_to_array.py /tmp/model_created/hello_world_float.tflite Project/model_data.cc
```

Then rebuild and flash. If your model uses other layers, register them in `Project/main.cpp` (e.g. `AddRelu()`) and raise the `MicroMutableOpResolver<N>` size.

## Troubleshooting

- **No UART text:** enable DTR; check the COM port; look at the LED pattern first.
- **`AllocateTensors failed` / fast blink:** increase `kArenaSize` or register a missing op.
- **Debugger says `FAULT ACK` on AP#2–4:** harmless, the SAM E54 has one debug port.
- **Debugger drops with `No ACK`:** try another USB cable or port, or lower the SWD clock.
- **Hang or fault right after start:** the stack is set to 16 KB in `Project/RTE/Device/ATSAME54P20A/same54p20a_flash.sct`; the default 1 KB was too small for Debug builds.

## Layout

```
Project/main.cpp       interpreter setup, inference loop, LED, result arrays
Project/platform.cc    UART (SERCOM2), DebugLog, time and target stubs for TFLM
Project/model_data.cc  the .tflite model as a C array (const, in Flash)
Project/tflm/          TFLM sources (generated, git-ignored)
tools/                 gather_tflm.py, tflite_to_array.py
docs/                  tflm_pipeline.html
```

## License

My code (`Project/main.cpp`, `Project/platform.cc`, `tools/`, `docs/`) is licensed under the Apache License 2.0, see [LICENSE](LICENSE).

Third-party code keeps its own licence:
- [TensorFlow Lite Micro](https://github.com/tensorflow/tflite-micro) and the `hello_world` model, Apache-2.0
- [FlatBuffers](https://github.com/google/flatbuffers), Apache-2.0
- Microchip SAME54 DFP files under `Project/RTE/` (startup, system, linker script), Apache-2.0 per their headers
