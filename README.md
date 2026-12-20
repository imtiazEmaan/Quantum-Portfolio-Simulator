# QuantSimulator

A C++17 desktop application for portfolio analysis, written as an Object-Oriented Programming course project.

It loads five years of daily prices for five assets, estimates their returns and how they move together, finds the efficient frontier (the best expected return for each level of risk), and simulates how a chosen portfolio's value could evolve over the next year.

## Features

| Tab | What it shows |
|---|---|
| Overview | Annual return and volatility per asset, the correlation matrix, and the growth of $1 in each asset |
| Efficient Frontier | The frontier curve, the five assets, the minimum-variance portfolio, a selectable frontier point with its weights, and your own allocation |
| Monte Carlo | 50 sample value paths, the distribution of final values, and the 5th percentile, median, 95th percentile and chance of loss |

The sidebar selects which assets to load, sets portfolio weights (or copies them from a frontier point), and configures the simulation: investment, horizon, number of paths, random seed, and model (historical bootstrap or normal).

## Data

`data/` holds daily OHLCV files for AAPL, MSFT, JPM, JNJ and TLT. The assets are aligned on their 1,254 common dates (22 Sep 2021 to 21 Sep 2026), which gives 1,253 daily returns. Only closing prices are used in calculations; the other columns are validated on load.

## Method

- **Returns:** daily simple returns, r = P(t) / P(t-1) - 1, on the aligned dates.
- **Statistics:** sample mean vector and covariance matrix (n - 1), annualised with 252 trading days.
- **Efficient frontier:** long-only, fully invested portfolios. Each point minimises variance for a target return, solved by projected gradient descent with Euclidean projection onto the probability simplex.
- **Monte Carlo:** each simulated day draws one whole historical day (bootstrap), so the assets keep their real joint movements, or draws from a normal distribution with the same mean and variance. A fixed seed reproduces the same paths.

All results are estimates from one historical sample, not forecasts.

## Design

| Class | Responsibility |
|---|---|
| `CsvParser` | Reads one CSV file into validated `Bar` rows; reports errors with file and line number |
| `MarketDataset` | Aligns several assets by date and computes the return matrix |
| `ReturnStatistics` | Mean vector and covariance matrix |
| `Portfolio` | Validated weights; portfolio return and risk |
| `EfficientFrontierSolver` | Minimum-variance portfolio and frontier points |
| `ReturnModel`, `BootstrapModel`, `NormalModel` | Abstract base class and two implementations of one day's return |
| `MonteCarloSimulator` | Runs seeded simulations with any `ReturnModel` |
| `AnalysisSession` | Owns all analysis state behind the GUI |
| `GuiApp` | Window, theme and drawing; calls `AnalysisSession` only on button clicks |

OOP concepts demonstrated: encapsulation (validated weights, read-only accessors), composition (`AnalysisSession` holds the dataset, statistics, solver and results), inheritance and runtime polymorphism (`ReturnModel`), RAII (`GuiApp`, file streams, `std::unique_ptr`), custom exceptions (`DataError`, `FrontierError`) and const-correctness.

## Build (Windows, MSYS2 UCRT64)

Install once, in the UCRT64 shell:

```
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-gdb
```

From the project folder:

```
cmake -S . -B build -G Ninja
cmake --build build
./build/main.exe
```

The first configure downloads GLFW, Dear ImGui and ImPlot, so it needs an internet connection. Run the program from the project folder so it can find `data/`.

## Tests

```
ctest --test-dir build --output-on-failure
```

| Test | Checks |
|---|---|
| `test_parser` | All five files parse with the expected row counts |
| `test_market_dataset` | Date alignment and return calculation |
| `test_portfolio` | Weight validation and portfolio statistics |
| `test_frontier` | Known two-asset answers, the five-asset minimum-variance portfolio, frontier ordering, invalid input and non-convergence |
| `test_session` | Loading, frontier, reproducible simulation, and that failed actions keep the previous state |

## Project layout

```
include/            public headers
src/data/           CsvParser, MarketDataset
src/engine/         Portfolio
src/math/           ReturnStatistics, EfficientFrontierSolver, Monte Carlo
src/app/            AnalysisSession
src/ui/             GuiApp
src/main.cpp        entry point
tests/              test programs
data/               the five CSV files
```

`src/data/data_fetcher.cpp` (live prices from Twelve Data) is kept for reference but is not built: the project uses only the local CSV files.
