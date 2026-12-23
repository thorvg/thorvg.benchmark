[![License](https://img.shields.io/badge/licence-MIT-green.svg?style=flat)](LICENSE)
[![Wikipedia](https://img.shields.io/badge/Wikipedia-000000?style=flat&logo=wikipedia&logoColor=white)](https://en.wikipedia.org/wiki/Thor_Vector_Graphics)
[![Discord](https://img.shields.io/badge/Community-5865f2?style=flat&logo=discord&logoColor=white)](https://discord.gg/n25xj6J6HM)
[![OpenCollective](https://img.shields.io/badge/OpenCollective-84B5FC?style=flat&logo=opencollective&logoColor=white)](https://opencollective.com/thorvg)

# ThorVG Benchmark

<p align="center">
  <img width="800" height="auto" src="https://github.com/thorvg/thorvg.site/blob/main/readme/example_stress.png">
</p>

This benchmark compares how fast **Skia** and **ThorVG** render the same animated scenes using idiomatic calls to each engine’s public API.

## How to read the benchmarks

**Compare engines within the same row.** FPS is 1,000 divided by the average frame time in milliseconds. Timing includes scene updates, drawing and presentation. It excludes setup, event handling and warmup frames. A **ThorVG / Skia** ratio of **1.40×** means ThorVG rendered 40% more frames per second in that test. A ratio below 1 means Skia had higher FPS.

Each scene draws 5,000 objects per frame except Blend (4,250). Both engines use the same seeded inputs. In the `default` scene, objects move by up to 50 px per axis and scale by 0.9–1.1× each frame. **Rotated** rows use `--scene=rotation` to add up to ±90° of rotation per object. Circle and RadialGradient disable rotation because their appearance is rotationally symmetric.

| Test case | What it draws | How to interpret the result |
| --- | --- | --- |
| Rect | Filled rectangles with independently varied widths and heights. | A baseline for solid fills. Compare with Rotated Rect to see how well the engine handles edges that no longer align with the pixel grid. |
| Circle | Filled circles with diameters from 10 to 200 px. | A baseline for curved edges. Use this as the reference for RadialGradient. |
| Stroke | Open connectors and closed speech bubbles with 2–8 px strokes, round caps and round joins. | Exercises general path stroking, including curves, turns and endpoints. The paths are built before timing. |
| StrokeDash | The same paths as Stroke with a repeating 12-unit dash and 10-unit gap. | Compare with Stroke at the same seed, scene and opacity to measure the cost of dashing. |
| StrokeRect | Filled rectangles with a 3 px white outline. | Compare with Rect in the same scene to see the cost of adding an outline. Rotated StrokeRect keeps both the fill and the outline. |
| LinearGradient | Rectangles with a two-color gradient from the top left to the bottom right. | Compare with Rect to see how a gradient fill changes frame time on the same geometry. |
| RadialGradient | Circles with a two-color gradient from the center to the edge. | Compare with Circle. Comparing directly with LinearGradient also changes the shape. |
| Blend | 4,250 squares cycling through [17 blend modes](src/common/blend_workload.hpp), 250 per mode, with alpha from 64 to 255. | Measures the combined cost of switching modes and compositing overlapping squares. The score cannot identify the cost of any one mode. |
| Image | One image (`test.png` by default) drawn 5,000 times at different sizes and positions. | Reusing one source gives the engine opportunities to batch draws. Compare with Rotated Image to see the effect of rotation. |
| MultiImage | 5,000 instances drawn from [25 PNGs](#image-assets) in a seeded sequence, with per-instance alpha from 253 to 255. | Frequent source changes can limit batching. Rotated MultiImage keeps the same image sequence and adds rotation. |

**How Stroke differs from StrokeRect.** Stroke cycles through three path types in nearly equal numbers. Open S-connectors use two cubic curves, rounded elbows use three straight segments and two cubic turns, and closed speech bubbles have four rounded corners and a triangular tail. The paths fit in boxes 48–200 px wide and high. This mix avoids Skia’s [shortcuts for simple shapes](https://skia.googlesource.com/skia/+/refs/heads/main/src/gpu/ganesh/SurfaceDrawContext.cpp). Check the JSON workload name before comparing runs. The current `designer-strokes-v1` results are not directly comparable with older rectangle-only Stroke results.

**StrokeDash** uses `strokeDash()` in ThorVG and `SkDashPathEffect::Make()` in Skia. Both configure the pattern before timing, start at offset zero and scale the pattern with each path. The 10-unit gap leaves space between round caps even at the maximum stroke width of 8. The JSON workload is `designer-stroke-dash-v1`.

**Why Image and MultiImage can differ so much.** With `--seed=12345`, the [MultiImage generator](src/common/multi_image_layout.hpp) changes image ID 4,808 times across 4,999 adjacent pairs. Both engines reuse that sequence every frame. An application that groups draws by image may see a different result. The ID changes describe the input sequence, not a measured count of GPU texture binds or draw calls.

## Tests

The shared benchmark logic and Python tools can be tested without installing
Skia, SDL, ThorVG, or WebGPU. A C++20 compiler, CMake, and Python 3.10+ are enough:

```bash
cmake -S . -B build-tests -DRECTBENCH_BUILD_BENCHMARKS=OFF -DBUILD_TESTING=ON
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

The suite checks statistics, seeded workloads, CLI validation, JSON output,
suite orchestration, reporting, and fairness in the actual benchmark loop.
A fake clock verifies warmup exclusion, exact frame budgets, and that update,
draw/synchronization, and presentation stay inside the timed interval. Failed
or interrupted runs must return an error without publishing partial results.

Adapter and factory tests compile selected, unchanged production method bodies
against recording API substitutes. They check both engines' submission and
presentation order and option forwarding in all 16 factories. Source-line
mapping attributes coverage to those method bodies; it does not measure the
substituted engine APIs, graphics initialization, or hardware behavior.
Use `-DBUILD_TESTING=OFF` to omit tests from a rendering benchmark build.

For coverage, CRAP scores, and a selected mutation sample, use GCC and its
matching `gcov`, with the quality tools installed in your Python environment:

```bash
python -m pip install -r tests/requirements-quality.txt
cmake -S . -B build-tests -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Debug \
  -DRECTBENCH_BUILD_BENCHMARKS=OFF -DBUILD_TESTING=ON -DRECTBENCH_TEST_COVERAGE=ON
cmake --build build-tests
python tests/quality.py --build-dir build-tests
```

Run this quality command instead of the separate CTest command: it runs the
tests while collecting coverage. It writes reports to the ignored
`build-test-quality/report/` directory. `--cmake` and `--gcov` accept alternate
tool paths; `--coverage-only` and `--mutations-only` allow separate collection
and mutation runs when investigating failures. `--mutation-prefix fairness-`
selects the fairness faults without repeating unrelated mutation checks.

CRAP combines cyclomatic complexity from Lizard with measured executable-line
coverage: `CC² * (1 - coverage)³ + CC`. Scores above 30 are reported for follow-up.
Functions without instrumentation have a null score;
they are excluded from the reported coverage denominator.

`tests/mutations.json` and `tests/fairness_mutations.json` define explicit
behavior-changing faults. Each mutant
runs against an isolated source copy after that copy passes its baseline tests.
Survivors, compile errors, and timeouts fail the quality command; only failing
tests or crashes kill a valid mutant. This selected sample is not exhaustive
mutation coverage or proof of correctness. The `tests` GitHub workflow runs
these checks on pushes and pull requests and uploads the reports.

## Quick Start (macOS)

### 1. Clone & Initialize

```bash
git clone <this-repo>
cd thorvg.benchmark
```

### 2. Install Dependencies

```bash
# System dependencies
brew install cmake ninja meson wgpu-native libomp python3

# vcpkg (one-time setup)
git clone https://github.com/microsoft/vcpkg.git
./vcpkg/bootstrap-vcpkg.sh
./vcpkg/vcpkg install skia sdl3 --triplet arm64-osx

# thorvg (optionally checkout to a specific tag for testing)
git clone https://github.com/thorvg/thorvg.git
meson setup thorvg/build thorvg -Dloaders=all -Dengines=all
ninja -C thorvg/build install
```

### 3. Build

```bash
PKG_CONFIG_PATH="/opt/homebrew/lib/pkgconfig:$PKG_CONFIG_PATH" \
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$HOME/vcpkg/scripts/buildsystems/vcpkg.cmake"

cmake --build build -j
```

### 4. Run

```bash
./build/rect_skia_sdl
./build/rect_tvg_sdl
./build/multiimage_skia_sdl
./build/multiimage_tvg_sdl
```

Run the same stroke paths at full opacity on the CPU or half opacity with rotation on GL.

```bash
./build/stroke_skia_sdl --backend=cpu --opacity=1 --vsync=0
./build/stroke_tvg_sdl --backend=cpu --opacity=1 --vsync=0

./build/stroke_skia_sdl --backend=gl --scene=rotation --opacity=0.5 --vsync=0
./build/stroke_tvg_sdl --backend=gl --scene=rotation --opacity=0.5 --vsync=0
```

## Benchmark CLI Options

| Option | Default | Description |
|--------|---------|-------------|
| `--backend=cpu\|gl\|webgpu` | `cpu` | Rendering backend |
| `--scene=default\|rotation` | `default` | Scene mode (rotation adds per-frame rotation) |
| `--seed=INT` | `12345` | RNG seed for deterministic output |
| `--frames=INT` | `1000` | Number of measured frames (at least 1) |
| `--warmup=INT` | `120` | Number of warmup frames |
| `--width=INT` | `2560` | Window/render width |
| `--height=INT` | `1440` | Window/render height |
| `--vsync=0\|1` | `0` | Enable VSync |
| `--opacity=FLOAT` | `1` | Stroke and StrokeDash opacity from 0 to 1 |
| `--output=PATH` | auto | Output JSON file path |

For `stroke` and `strokedash`, `--opacity` applies to every path. Both engines round the value to 8-bit alpha, so `0.5` becomes `128/255`. With a fixed seed, changing opacity preserves the geometry, colors and animation. Use `0` only to check that the strokes disappear. The JSON metadata records the requested opacity.

The frame timer includes update, drawing, and presentation. Setup and event
processing are excluded, and warmup frames never enter the reported statistics.

### Examples

```bash
# Quick test with fewer frames
./build/rect_skia_sdl --frames=100 --warmup=10

# Test with specific backend
./build/rect_tvg_sdl --backend=gl

# Rotation scene mode
./build/rect_tvg_sdl --scene=rotation

# Verify deterministic output (checksums should match)
./build/rect_skia_sdl --backend=cpu --seed=42 --frames=1
./build/rect_tvg_sdl --backend=cpu --seed=42 --frames=1
```

## Tools

### `run_all.py` – Run Benchmark Suite

Run a matrix of benchmarks across multiple engines, backends, and scenes:

```bash
# Basic usage
python3 tools/run_all.py --runs 3 -- --frames=200 --warmup=20

# Build before running
python3 tools/run_all.py --build --runs 3 -- --frames=200 --warmup=20

# Compare solid and dashed strokes on identical paths
python3 tools/run_all.py --benchmarks=stroke,strokedash --backends=gl --seed=12345 --runs=3 -- --frames=200 --warmup=30

# Specific benchmarks only
python3 tools/run_all.py --benchmarks=rect,circle --runs 3

# CPU backend only
python3 tools/run_all.py --backends=cpu --runs 5

# Fixed seed for reproducibility
python3 tools/run_all.py --seed=42 --runs 3
```

**Options:**

| Option | Default | Description |
|--------|---------|-------------|
| `--runs N` | `3` | Number of runs per variant |
| `--benchmarks=...` | all | Comma-separated: `rect,circle,stroke,strokedash,image,multiimage,lineargradient,radialgradient` |
| `--engines=...` | `skia,thorvg` | Engines to test |
| `--backends=...` | `cpu,gl` | Backends: `cpu`, `gl`, `webgpu` (ThorVG only) |
| `--scenes=...` | `default,rotation` | Scene modes |
| `--build` | off | Build with CMake before running |
| `--seed N` | - | Fixed seed for ALL runs (use for measuring variance with identical input) |
| `--seed-base N` | `12345` | Base for per-run seeds. Each run uses a different seed derived from this base. Same seed across all engines/backends within each run for fair comparison. |
| `--output-dir PATH` | auto | Results directory (default: `results_suite_<timestamp>`) |
| `--dry-run` | off | Print commands without executing |

**Seed behavior:** By default, run 1 uses seed derived from `12345+0`, run 2 from `12345+1`, etc. This ensures:
- Different random input each run
- Same input for all engines/backends within a run (fair comparison)

**Output:** Results are saved to `results_suite_<timestamp>/` with:
- Per-run JSON files organized by benchmark/engine/backend/scene
- `summary.json` with aggregated statistics

---

### `repeat_seed.py` – Repeat with Fixed Seed

Run the same benchmark multiple times with identical or varied seeds:

```bash
# Fixed seed (all runs identical)
python3 tools/repeat_seed.py --runs 5 --seed 42 -- \
  ./build/rect_skia_sdl --backend=cpu --frames=200 --warmup=20

# Random seeds per run (measure variance)
python3 tools/repeat_seed.py --runs 5 -- \
  ./build/rect_tvg_sdl --backend=gl --frames=200
```

**Options:**

| Option | Default | Description |
|--------|---------|-------------|
| `--runs N` | `5` | Number of runs |
| `--seed N` | random | Fixed seed (omit for different seed per run) |
| `--output-dir PATH` | `results_repeat` | Output directory |
| `--timeout-seconds N` | none | Kill run if exceeded |
| `--dry-run` | off | Print commands without executing |

---

### `generate_report.py` – Generate Markdown Report

Create a comparison table from benchmark results:

```bash
python3 tools/generate_report.py results_suite_*/summary.json
```

**Output:** Prints a Markdown table comparing FPS across engines and backends.

## Output Format

Benchmark results are written as JSON:

```json
{
  "stats": {
    "avg_ms": 1.23,
    "median_ms": 1.20,
    "p95_ms": 1.50,
    "p99_ms": 1.80,
    "min_ms": 1.00,
    "max_ms": 2.00,
    "stddev_ms": 0.15,
    "fps": 810.37
  },
  "metadata": {
    "engine": "skia",
    "backend": "cpu",
    "seed": 12345,
    "resolution": "2560x1440"
  }
}
```

## Linux

Linux builds are validated via GitHub Actions. See [`.github/workflows/linux.yml`](.github/workflows/linux.yml) for the CI configuration.

### Dependencies (Ubuntu 22.04)

```bash
sudo apt-get install -y \
  cmake ninja-build pkg-config python3 meson curl unzip \
  autoconf autoconf-archive automake libtool libtool-bin \
  libgl1-mesa-dev libegl1-mesa-dev \
  libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxext-dev libxfixes-dev

# vcpkg + Skia
git clone https://github.com/microsoft/vcpkg.git
./vcpkg/bootstrap-vcpkg.sh
./vcpkg/vcpkg install skia sdl3 --triplet x64-linux

# thorvg (optionally checkout to a specific tag for testing)
git clone https://github.com/thorvg/thorvg.git
meson setup thorvg/build thorvg -Dloaders=all -Dengines=all
ninja -C thorvg/build install
```

### Build

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$HOME/vcpkg/scripts/buildsystems/vcpkg.cmake"
cmake --build build -j
```

## Clean Rebuild

```bash
rm -rf build
# Repeat the build step
```

## Image Assets

The [Kenney Animal Pack](resource/image/kenney-animal-pack/README.md) provides
80 2D PNG assets (72 unique file contents) for image benchmarks. The
`multiimage` manifest uses 25 byte-distinct files from this pack and
selects them deterministically with the benchmark seed. These assets are CC0,
separately from this repository's MIT license; the original [license
notice](resource/image/kenney-animal-pack/License.txt) is included.

## Notes

- **Skia**: Installed via vcpkg
- **ThorVG**: Built from the `thorvg` [repo](https://github.com/thorvg/thorvg)
- **wgpu-native**: See the [guide](https://github.com/thorvg/thorvg/wiki/WebGPU-Engine-Development)
