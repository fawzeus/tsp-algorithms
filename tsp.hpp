// Six ways to attack the Travelling Salesman Problem.
//
// Every algorithm is a small state machine: call step() to do one piece of work
// (check one route, add one city, apply one move, run one generation...).
// That makes them easy to animate: draw, step, draw again.
// To just get an answer: solver.run();
//
// Header only, C++17, no dependencies.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <string>
#include <vector>

namespace tsp {

struct City { double x, y; };
using Tour = std::vector<int>;               // the order in which the cities are visited; the route closes itself
constexpr double INF = std::numeric_limits<double>::infinity();

// n cities scattered over a W x H km map, never too close together (so every dot stays visible).
inline std::vector<City> randomCities(int n, unsigned seed, double W = 1400, double H = 1000) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> X(0.04 * W, 0.96 * W), Y(0.05 * H, 0.95 * H);
    double gap = 0.55 * std::sqrt(W * H / n);
    std::vector<City> c;
    while ((int)c.size() < n) {
        City p{X(rng), Y(rng)};
        bool ok = true;
        for (const City& q : c)
            if (std::hypot(p.x - q.x, p.y - q.y) < gap) { ok = false; break; }
        if (ok) c.push_back(p);
        else gap *= 0.9995;                  // never get stuck
    }
    return c;
}

struct Map {
    std::vector<City> city;
    int n;
    std::vector<double> d;                   // every distance, computed once

    explicit Map(std::vector<City> c) : city(std::move(c)), n((int)city.size()), d((size_t)n * n) {
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                d[(size_t)i * n + j] = std::hypot(city[i].x - city[j].x, city[i].y - city[j].y);
    }
    double dist(int a, int b) const { return d[(size_t)a * n + b]; }
    double length(const Tour& t) const {
        double s = 0;
        for (size_t k = 0; k < t.size(); ++k) s += dist(t[k], t[(k + 1) % t.size()]);
        return s;
    }
};

inline Tour randomTour(int n, std::mt19937& rng) {
    Tour t(n);
    std::iota(t.begin(), t.end(), 0);
    std::shuffle(t.begin(), t.end(), rng);
    return t;
}

// ------------------------------------------------------------------ the common shape
struct Solver {
    const Map& m;
    Tour cur;                 // what the algorithm is looking at right now
    Tour bestTour;            // the shortest complete route found so far
    double bestLen = INF;
    long long work = 0;       // routes checked, moves tried, tours built...
    bool done = false;

    explicit Solver(const Map& map) : m(map) {}
    virtual ~Solver() = default;
    virtual const char* name() const = 0;
    virtual bool step() = 0;  // one piece of work; returns false once there is nothing left to do
    void run() { while (step()) {} }

protected:
    bool offer(const Tour& t, double len) {
        if (len >= bestLen - 1e-9) return false;
        bestLen = len;
        bestTour = t;
        return true;
    }
};

// ------------------------------------------------------------------ 1. brute force
// Try every route. City 0 is home, and each route is the same as its mirror image
// (driven backwards), so there are (n-1)!/2 different routes.
struct BruteForce : Solver {
    Tour perm;
    bool started = false;
    double total;             // how many routes there are

    explicit BruteForce(const Map& map) : Solver(map), perm(map.n) {
        std::iota(perm.begin(), perm.end(), 0);
        total = 1;
        for (int k = 2; k < m.n; ++k) total *= k;
        total /= 2;
    }
    const char* name() const override { return "Brute force"; }

    bool step() override {
        if (done) return false;
        do {
            if (started && !std::next_permutation(perm.begin() + 1, perm.end())) { done = true; return false; }
            started = true;
        } while (perm[1] > perm[m.n - 1]);   // the mirror image of a route already checked
        cur = perm;
        ++work;
        offer(cur, m.length(cur));
        return true;
    }
};

// The same brute force, as fast as one CPU core can go.
// For every pair a < b the route is  0 -> a -> (the rest, in every order) -> b -> 0.
// Returns the number of routes checked, which is exactly (n-1)!/2.
// history (optional) receives every new best route, with how many routes had been checked by then.
inline long long bruteForceAll(const Map& m, Tour& best, double& bestLen,
                               std::vector<std::pair<long long, Tour>>* history = nullptr) {
    const int n = m.n;
    bestLen = INF;
    long long count = 0;
    if (n < 4) { best.resize(n); std::iota(best.begin(), best.end(), 0); bestLen = m.length(best); return 1; }
    std::vector<int> rest;
    double D[32][32];
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) D[i][j] = m.dist(i, j);
    int a = 0, b = 0, k = 0;
    struct Rec {
        int& k; int& b; std::vector<int>& rest; double (&D)[32][32];
        long long& count; double& bestLen; Tour& best; int& a;
        std::vector<std::pair<long long, Tour>>* history;
        void go(int depth, int last, double len) {
            if (depth == k - 1) {                      // one city left: the route is complete
                int c = rest[depth];
                double total = len + D[last][c] + D[c][b] + D[b][0];
                ++count;
                if (total < bestLen) {
                    bestLen = total;
                    best.assign({0, a});
                    best.insert(best.end(), rest.begin(), rest.end());
                    best.push_back(b);
                    if (history) history->push_back({count, best});
                }
                return;
            }
            for (int i = depth; i < k; ++i) {
                std::swap(rest[depth], rest[i]);
                go(depth + 1, rest[depth], len + D[last][rest[depth]]);
                std::swap(rest[depth], rest[i]);
            }
        }
    } rec{k, b, rest, D, count, bestLen, best, a, history};
    for (a = 1; a < n; ++a)
        for (b = a + 1; b < n; ++b) {
            rest.clear();
            for (int c = 1; c < n; ++c) if (c != a && c != b) rest.push_back(c);
            k = (int)rest.size();
            if (k == 0) {                             // n == 3 is handled above; kept for safety
                ++count;
                double total = D[0][a] + D[a][b] + D[b][0];
                if (total < bestLen) { bestLen = total; best = {0, a, b}; }
                continue;
            }
            rec.go(0, a, D[0][a]);
        }
    return count;
}

// ------------------------------------------------------------------ 2. nearest neighbour
// Start at home; always drive to the closest city you haven't visited yet.
struct NearestNeighbour : Solver {
    std::vector<char> used;

    NearestNeighbour(const Map& map, int start = 0) : Solver(map), used(map.n, 0) {
        cur = {start};
        used[start] = 1;
    }
    const char* name() const override { return "Nearest neighbour"; }

    bool step() override {
        if (done) return false;
        int from = cur.back(), next = -1;
        double bd = INF;
        for (int c = 0; c < m.n; ++c) {
            if (used[c]) continue;
            ++work;
            if (m.dist(from, c) < bd) { bd = m.dist(from, c); next = c; }
        }
        cur.push_back(next);
        used[next] = 1;
        if ((int)cur.size() == m.n) {
            offer(cur, m.length(cur));
            done = true;
        }
        return !done;
    }
};

// ------------------------------------------------------------------ 3. 2-opt
// Take two edges (a,b) and (c,d), and reconnect them as (a,c) and (b,d) by reversing the
// path from b to c. Every step applies the move that shortens the route the most.
// When no move helps any more, the route is "2-optimal": it has no crossings left.
struct TwoOpt : Solver {
    int moves = 0;
    int ea = -1, eb = -1, ec = -1, ed = -1;   // the last move: removed (a,b),(c,d), added (a,c),(b,d)
    double lastGain = 0;

    TwoOpt(const Map& map, Tour start) : Solver(map) {
        cur = std::move(start);
        offer(cur, m.length(cur));
    }
    const char* name() const override { return "2-opt"; }

    bool step() override {
        if (done) return false;
        const int n = m.n;
        double best = 1e-9;
        int bi = -1, bj = -1;
        for (int i = 0; i < n - 2; ++i) {
            int a = cur[i], b = cur[i + 1];
            for (int j = i + 2; j < n; ++j) {
                if (i == 0 && j == n - 1) continue;   // these two edges touch
                int c = cur[j], d = cur[(j + 1) % n];
                double gain = m.dist(a, b) + m.dist(c, d) - m.dist(a, c) - m.dist(b, d);
                ++work;
                if (gain > best) { best = gain; bi = i; bj = j; }
            }
        }
        if (bi < 0) { done = true; return false; }
        ea = cur[bi]; eb = cur[bi + 1]; ec = cur[bj]; ed = cur[(bj + 1) % n];
        lastGain = best;
        std::reverse(cur.begin() + bi + 1, cur.begin() + bj + 1);
        ++moves;
        bestLen = m.length(cur);
        bestTour = cur;
        return true;
    }
};

// ------------------------------------------------------------------ 4. simulated annealing
// Start from a random route and try random 2-opt moves. A shorter route is always kept.
// A longer one is kept with probability e^(-delta/T). The temperature T starts high
// (anything goes) and cools down slowly, until only improvements get through.
struct Annealing : Solver {
    std::mt19937 rng;
    long long iters, it = 0, batch;
    double T, T0, Tend, alpha, curLen;
    long long accepted = 0, uphill = 0;
    struct Sample { long long it; double T, cur, best; };
    std::vector<Sample> history;              // one sample per step(), for plotting

    Annealing(const Map& map, unsigned seed, long long iterations, long long batchSize = 0)
        : Solver(map), rng(seed), iters(iterations) {
        const int n = m.n;
        batch = batchSize > 0 ? batchSize : std::max<long long>(1, iters / 600);
        cur = randomTour(n, rng);
        curLen = m.length(cur);
        offer(cur, curLen);
        // start hot: a typical uphill move is accepted 80% of the time
        double up = 0;
        int cnt = 0;
        for (int k = 0; k < 400; ++k) {
            int i, j;
            pick(i, j);
            double dl = delta(i, j);
            if (dl > 0) { up += dl; ++cnt; }
        }
        T0 = T = cnt ? -(up / cnt) / std::log(0.8) : 1.0;
        // finish cold: then only moves that shorten the route a tiny bit can still sneak in
        double nn = 0;
        for (int a = 0; a < n; ++a) {
            double b = INF;
            for (int c = 0; c < n; ++c) if (c != a) b = std::min(b, m.dist(a, c));
            nn += b;
        }
        Tend = 0.002 * nn / n;
        alpha = std::pow(Tend / T0, 1.0 / (double)iters);
        history.push_back({0, T, curLen, bestLen});
    }
    const char* name() const override { return "Simulated annealing"; }

    void pick(int& i, int& j) {
        std::uniform_int_distribution<int> P(0, m.n - 1);
        do { i = P(rng); j = P(rng); if (i > j) std::swap(i, j); } while (j - i < 1 || (i == 0 && j == m.n - 1));
    }
    double delta(int i, int j) const {          // reverse cur[i..j]
        const int n = m.n;
        int a = cur[(i - 1 + n) % n], b = cur[i], c = cur[j], d = cur[(j + 1) % n];
        return m.dist(a, c) + m.dist(b, d) - m.dist(a, b) - m.dist(c, d);
    }
    void reverse(int i, int j) {                // reverse the shorter side: same route, less work
        const int n = m.n;
        int len = j - i + 1;
        if (len * 2 <= n) { std::reverse(cur.begin() + i, cur.begin() + j + 1); return; }
        int p = (j + 1) % n, q = (i - 1 + n) % n;
        for (int k = 0; k < (n - len) / 2; ++k) {
            std::swap(cur[p], cur[q]);
            p = (p + 1) % n;
            q = (q - 1 + n) % n;
        }
    }

    bool step() override {
        if (done) return false;
        std::uniform_real_distribution<double> U(0, 1);
        long long end = std::min(iters, it + batch);
        for (; it < end; ++it) {
            int i, j;
            pick(i, j);
            double dl = delta(i, j);
            ++work;
            if (dl < 0 || U(rng) < std::exp(-dl / T)) {
                reverse(i, j);
                curLen += dl;
                ++accepted;
                if (dl > 0) ++uphill;
                if (curLen < bestLen - 1e-9) { bestLen = curLen; bestTour = cur; }
            }
            T *= alpha;
        }
        curLen = m.length(cur);                 // no rounding drift
        bestLen = m.length(bestTour);
        history.push_back({it, T, curLen, bestLen});
        if (it >= iters) { done = true; cur = bestTour; }
        return !done;
    }
};

// ------------------------------------------------------------------ 5. genetic algorithm
// A population of random routes. Each generation the shorter routes win tournaments (best of 6),
// pairs of winners have a child (order crossover), and some children mutate
// (a random piece of the route is reversed). The two best routes always survive.
struct Genetic : Solver {
    std::mt19937 rng;
    int P, gens, gen = 0;
    double pm;
    std::vector<Tour> pop;
    std::vector<double> len;
    struct Sample { int gen; double best, mean, worst; };
    std::vector<Sample> history;

    Genetic(const Map& map, unsigned seed, int population, int generations, double mutation = 0.5)
        : Solver(map), rng(seed), P(population), gens(generations), pm(mutation) {
        for (int k = 0; k < P; ++k) pop.push_back(randomTour(m.n, rng));
        evaluate();
    }
    const char* name() const override { return "Genetic algorithm"; }

    // The child keeps p1[i..j] in place and takes every other city in the order it appears in p2.
    static Tour orderCrossover(const Tour& p1, const Tour& p2, int i, int j) {
        const int n = (int)p1.size();
        Tour child(n, -1);
        std::vector<char> has(n, 0);
        for (int k = i; k <= j; ++k) { child[k] = p1[k]; has[p1[k]] = 1; }
        int w = (j + 1) % n;
        for (int k = 0; k < n; ++k) {
            int c = p2[(j + 1 + k) % n];
            if (has[c]) continue;
            child[w] = c;
            w = (w + 1) % n;
        }
        return child;
    }
    int tournament() {
        std::uniform_int_distribution<int> R(0, P - 1);
        int b = R(rng);
        for (int k = 0; k < 5; ++k) { int c = R(rng); if (len[c] < len[b]) b = c; }
        return b;
    }
    void evaluate() {
        len.resize(P);
        double s = 0, w = 0;
        int bi = 0;
        for (int k = 0; k < P; ++k) {
            len[k] = m.length(pop[k]);
            s += len[k];
            w = std::max(w, len[k]);
            if (len[k] < len[bi]) bi = k;
        }
        offer(pop[bi], len[bi]);
        cur = pop[bi];
        history.push_back({gen, len[bi], s / P, w});
    }

    bool step() override {
        if (done) return false;
        const int n = m.n;
        std::vector<int> order(P);
        std::iota(order.begin(), order.end(), 0);
        std::partial_sort(order.begin(), order.begin() + 2, order.end(), [&](int a, int b) { return len[a] < len[b]; });
        std::vector<Tour> next = {pop[order[0]], pop[order[1]]};   // elitism
        std::uniform_int_distribution<int> R(0, n - 1);
        std::uniform_real_distribution<double> U(0, 1);
        while ((int)next.size() < P) {
            const Tour& a = pop[tournament()];
            const Tour& b = pop[tournament()];
            int i = R(rng), j = R(rng);
            if (i > j) std::swap(i, j);
            Tour child = orderCrossover(a, b, i, j);
            if (U(rng) < pm) {
                int x = R(rng), y = R(rng);
                if (x > y) std::swap(x, y);
                std::reverse(child.begin() + x, child.begin() + y + 1);
            }
            next.push_back(std::move(child));
            ++work;
        }
        pop.swap(next);
        ++gen;
        evaluate();
        if (gen >= gens) done = true;
        return !done;
    }
};

// ------------------------------------------------------------------ 6. ant colony
// Ants build routes city by city. From city i they pick city j with a chance proportional to
// pheromone(i,j) * (1/distance(i,j))^beta. Afterwards every trail evaporates a little, and each
// ant leaves pheromone on its route: the shorter the route, the more it leaves. The best route
// so far gets an extra dose, as if every ant had walked it (elitist ant system). Good edges get busier and busier.
struct AntColony : Solver {
    std::mt19937 rng;
    int ants, iters, it = 0;
    double alpha = 1, beta, rho, elite;
    std::vector<double> tau, eta;             // pheromone, and (1/d)^beta, for every pair
    std::vector<Tour> antTours;               // the routes of the last iteration
    std::vector<double> antLens;
    struct Sample { int it; double best, iterBest; };
    std::vector<Sample> history;

    AntColony(const Map& map, unsigned seed, int nAnts, int iterations, double beta_ = 3, double rho_ = 0.5,
              double elite_ = -1)
        : Solver(map), rng(seed), ants(nAnts), iters(iterations), beta(beta_), rho(rho_),
          elite(elite_ > 0 ? elite_ : nAnts) {
        const int n = m.n;
        tau.assign((size_t)n * n, 0);
        eta.assign((size_t)n * n, 0);
        NearestNeighbour nn(m);
        nn.run();
        double t0 = ants / nn.bestLen;        // the usual starting level
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                if (i != j) {
                    tau[(size_t)i * n + j] = t0;
                    eta[(size_t)i * n + j] = std::pow(1.0 / m.dist(i, j), beta);
                }
    }
    const char* name() const override { return "Ant colony"; }
    double pheromone(int a, int b) const { return tau[(size_t)a * m.n + b]; }

    Tour walk() {
        const int n = m.n;
        std::uniform_int_distribution<int> S(0, n - 1);
        std::uniform_real_distribution<double> U(0, 1);
        Tour t = {S(rng)};
        std::vector<char> used(n, 0);
        used[t[0]] = 1;
        std::vector<double> w(n);
        for (int s = 1; s < n; ++s) {
            int i = t.back();
            double sum = 0;
            for (int j = 0; j < n; ++j) {
                w[j] = used[j] ? 0 : tau[(size_t)i * n + j] * eta[(size_t)i * n + j];
                sum += w[j];
            }
            double r = U(rng) * sum;
            int pick = -1;
            for (int j = 0; j < n; ++j) {
                if (used[j]) continue;
                pick = j;
                r -= w[j];
                if (r <= 0) break;
            }
            t.push_back(pick);
            used[pick] = 1;
        }
        return t;
    }
    void deposit(const Tour& t, double amount) {
        const int n = m.n;
        for (int k = 0; k < n; ++k) {
            int a = t[k], b = t[(k + 1) % n];
            tau[(size_t)a * n + b] += amount;
            tau[(size_t)b * n + a] += amount;
        }
    }

    bool step() override {
        if (done) return false;
        antTours.clear();
        antLens.clear();
        int bi = 0;
        for (int k = 0; k < ants; ++k) {
            antTours.push_back(walk());
            antLens.push_back(m.length(antTours.back()));
            if (antLens[k] < antLens[bi]) bi = k;
            ++work;
        }
        offer(antTours[bi], antLens[bi]);
        for (double& t : tau) t *= 1 - rho;   // evaporation
        for (int k = 0; k < ants; ++k) deposit(antTours[k], 1.0 / antLens[k]);
        deposit(bestTour, elite / bestLen);
        cur = antTours[bi];
        ++it;
        history.push_back({it, bestLen, antLens[bi]});
        if (it >= iters) done = true;
        return !done;
    }
};

// ------------------------------------------------------------------ settings used in the video
// Scaled with the number of cities, so the same settings work for 15 and for 200 cities.
struct Settings {
    long long saIters;
    int gaPop, gaGens, antCount, antIters;
};
inline Settings defaults(int n) {
    return {std::max<long long>(1000000, 100000LL * n), 100, std::max(1000, 50 * n), std::min(n, 25), std::max(100, 3 * n / 2)};
}

inline double seconds(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

}  // namespace tsp
