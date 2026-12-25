# Travelling Salesman: 6 algorithms compared

Source code for the Travelling Salesman video on [Coder2B](https://www.youtube.com/@coder2b).

Visit every city once, come back home, and drive as little as possible.
Fifteen cities already have 43,589,145,600 possible routes. This repo has six ways to attack the problem,
and an SFML app that races them side by side on the same map.

| # | Algorithm | Idea |
|---|---|---|
| 1 | Brute force | Try every route. Perfect, and hopeless beyond about 12 cities |
| 2 | Nearest neighbour | Always drive to the closest city you haven't visited |
| 3 | 2-opt | Remove a crossing: swap two roads by reversing the part in between, until no swap helps |
| 4 | Simulated annealing | Random 2-opt swaps; worse routes are sometimes kept, less and less often as it "cools" |
| 5 | Genetic algorithm | A population of routes; tournaments, order crossover, inversion mutation, elitism |
| 6 | Ant colony | Ants pick roads by pheromone and distance; short routes leave more pheromone |

## Build and run

You need a C++17 compiler and **SFML 3**.

```bash
# Debian / Ubuntu 25.04+:   sudo apt install g++ make libsfml-dev
# Arch:                     sudo pacman -S sfml
# macOS:                    brew install sfml
make
./tsp                  # race on 60 random cities
./tsp 200 7            # 200 cities, map number 7
./tsp --bench 200 1    # no window: length and time of every algorithm
```

| Key | Does |
|---|---|
| Space | pause |
| N | a new map |
| Up / Down | 10 more / fewer cities |
| R | restart |
| Esc | quit |

Every panel gets the same CPU time per frame (2 ms), so the race is fair.
Brute force shows the route it is checking right now and how much of the job is done (spoiler: not much).

## How it works

Everything is in [`tsp.hpp`](tsp.hpp), header only, no dependencies. Each algorithm is a small state machine:
`step()` does one piece of work (checks one route, adds one city, applies one swap, runs one generation...),
which makes them easy to animate. To just get an answer, call `run()`.

```cpp
#include "tsp.hpp"
tsp::Map map(tsp::randomCities(200, 1));
tsp::Annealing sa(map, /*seed*/ 1, /*swaps*/ 20'000'000);
sa.run();
printf("%.0f km\n", sa.bestLen);
```

- **Brute force** fixes city 0 as home and skips every route's mirror image, so it checks exactly (n-1)!/2 routes.
  `bruteForceAll()` is the fast version: on one laptop core it checked all 43.6 billion routes of a
  15-city map in under 9 minutes.
- **2-opt** applies the best swap each step, until none helps. The result has no crossings.
- **Simulated annealing** starts hot enough that a typical uphill swap is accepted 80% of the time, and cools
  geometrically. It reverses the shorter side of the route, which is the same route with less work.
- **Genetic algorithm**: order crossover (OX) keeps a piece of one parent and takes the other cities in the order of
  the second parent, so every child is a valid route.
- **Ant colony**: elitist ant system, pheromone x (1/distance)^3, evaporation 0.5.

The settings used in the video are in `tsp::defaults(n)`, scaled with the number of cities.

## Results from the video (my laptop, one core)

15 cities (brute force found the perfect route, 4,223 km):

| Algorithm | Route | Time |
|---|---|---|
| Brute force | perfect | 8 min 52 s |
| Nearest neighbour | +14.0% | 0.4 µs |
| 2-opt (from nearest neighbour) | +5.3% | 2 µs |
| Simulated annealing | perfect | 72 ms |
| Genetic algorithm | perfect | 28 ms |
| Ant colony | perfect | 1.1 ms |

200 cities (compared with the best route found by a much longer search):

| Algorithm | Route | Time |
|---|---|---|
| Nearest neighbour | +23.5% | 0.07 ms |
| 2-opt (from nearest neighbour) | +2.2% | 2.3 ms |
| Simulated annealing | +0.6% | 1.1 s |
| Genetic algorithm | +13.9% | 1.8 s |
| Ant colony | +5.6% | 0.73 s |

Times depend on your machine. Lengths can differ slightly with another compiler or other flags,
because floating-point rounding changes some of the random choices.
