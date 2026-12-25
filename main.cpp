// Six Travelling Salesman algorithms racing side by side on the same map.
//
//   ./tsp                   race on 60 random cities
//   ./tsp 200 7             200 cities, map number 7
//   ./tsp --bench 200 1     no window: print length and time of every algorithm
//
// Keys: Space pause | N new map | Up/Down more/fewer cities | R restart | Esc quit
// Every panel gets the same CPU time per frame, so the race is fair.
#include <SFML/Graphics.hpp>

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#include "tsp.hpp"

using namespace tsp;
using Clock = std::chrono::steady_clock;

const sf::Color COLORS[6] = {{237, 120, 120}, {143, 184, 222}, {150, 222, 180}, {242, 178, 120}, {191, 161, 230}, {250, 212, 120}};

std::vector<std::unique_ptr<Solver>> makeSolvers(const Map& m, unsigned seed) {
    auto S = defaults(m.n);
    std::vector<std::unique_ptr<Solver>> v;
    v.push_back(std::make_unique<BruteForce>(m));
    v.push_back(std::make_unique<NearestNeighbour>(m));
    NearestNeighbour nn(m);
    nn.run();
    v.push_back(std::make_unique<TwoOpt>(m, nn.bestTour));
    v.push_back(std::make_unique<Annealing>(m, seed, S.saIters));
    v.push_back(std::make_unique<Genetic>(m, seed, S.gaPop, S.gaGens));
    v.push_back(std::make_unique<AntColony>(m, seed, S.antCount, S.antIters));
    return v;
}

std::string fmt(double v, int digits) { char b[64]; snprintf(b, sizeof b, "%.*f", digits, v); return b; }
std::string timeStr(double s) { return s < 1e-3 ? fmt(s * 1e6, 0) + " us" : s < 1 ? fmt(s * 1e3, 1) + " ms" : fmt(s, 2) + " s"; }

int bench(int n, unsigned seed) {
    Map m(randomCities(n, seed));
    printf("%d cities, map %u\n", n, seed);
    auto solvers = makeSolvers(m, 1);
    for (auto& s : solvers) {
        if (dynamic_cast<BruteForce*>(s.get()) && n > 13) { printf("%-20s skipped (%d cities is too many)\n", s->name(), n); continue; }
        auto t0 = Clock::now();
        if (auto* b = dynamic_cast<BruteForce*>(s.get())) bruteForceAll(m, b->bestTour, b->bestLen);
        else s->run();
        printf("%-20s %10.1f km  %10s\n", s->name(), s->bestLen, timeStr(seconds(t0)).c_str());
    }
    return 0;
}

// a line with some thickness
void thick(sf::VertexArray& va, sf::Vector2f a, sf::Vector2f b, float w, sf::Color c) {
    sf::Vector2f d = b - a;
    float L = std::sqrt(d.x * d.x + d.y * d.y);
    if (L < 1e-3f) return;
    sf::Vector2f n(-d.y / L * w / 2, d.x / L * w / 2);
    for (auto p : {a + n, b + n, b - n, a + n, b - n, a - n}) va.append(sf::Vertex{p, c});
}

bool loadFont(sf::Font& f) {
    for (const char* p : {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans.ttf",
                          "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf", "/System/Library/Fonts/Supplemental/Arial.ttf",
                          "/Library/Fonts/Arial.ttf", "C:/Windows/Fonts/arial.ttf"})
        if (f.openFromFile(p)) return true;
    return false;
}

int main(int argc, char** argv) {
    if (argc >= 2 && std::string(argv[1]) == "--bench")
        return bench(argc > 2 ? atoi(argv[2]) : 200, argc > 3 ? atoi(argv[3]) : 1);
    int n = argc > 1 ? atoi(argv[1]) : 60;
    unsigned seed = argc > 2 ? atoi(argv[2]) : 1;

    sf::ContextSettings cs;
    cs.antiAliasingLevel = 8;
    sf::RenderWindow win(sf::VideoMode({1500, 860}), "Travelling Salesman: 6 algorithms", sf::State::Windowed, cs);
    win.setFramerateLimit(60);
    sf::Font font;
    bool hasFont = loadFont(font);
    if (!hasFont) fprintf(stderr, "no font found: the panels will have no text\n");

    std::unique_ptr<Map> map;
    std::vector<std::unique_ptr<Solver>> solvers;
    double used[6];
    bool paused = false;
    auto restart = [&] {
        map = std::make_unique<Map>(randomCities(n, seed));
        solvers = makeSolvers(*map, 1);
        for (double& u : used) u = 0;
    };
    restart();

    while (win.isOpen()) {
        while (auto ev = win.pollEvent()) {
            if (ev->is<sf::Event::Closed>()) win.close();
            if (auto* k = ev->getIf<sf::Event::KeyPressed>()) {
                using K = sf::Keyboard::Key;
                if (k->code == K::Escape) win.close();
                if (k->code == K::Space) paused = !paused;
                if (k->code == K::R) restart();
                if (k->code == K::N) { ++seed; restart(); }
                if (k->code == K::Up) { n = std::min(500, n + 10); restart(); }
                if (k->code == K::Down) { n = std::max(5, n - 10); restart(); }
            }
        }
        // the same budget for everyone: 2 ms of work per panel per frame
        if (!paused)
            for (int i = 0; i < 6; ++i) {
                if (solvers[i]->done) continue;   // or the clock calls themselves keep adding up
                auto t0 = Clock::now();
                while (!solvers[i]->done && seconds(t0) < 0.002) solvers[i]->step();
                used[i] += seconds(t0);
            }
        win.clear(sf::Color::Black);
        for (int i = 0; i < 6; ++i) {
            float px = 10 + (i % 3) * 497.f, py = 10 + (i / 3) * 425.f, pw = 487, ph = 415;
            float s = std::min((pw - 20) / 1400, (ph - 90) / 1000);
            auto P = [&](int c) { return sf::Vector2f(px + 10 + (float)map->city[c].x * s, py + 40 + (float)map->city[c].y * s); };
            sf::RectangleShape frame({pw, ph});
            frame.setPosition({px, py});
            frame.setFillColor(sf::Color::Transparent);
            frame.setOutlineColor(solvers[i]->done ? COLORS[i] : sf::Color(56, 56, 56));
            frame.setOutlineThickness(1.5f);
            win.draw(frame);
            sf::VertexArray va(sf::PrimitiveType::Triangles);
            const Solver& sv = *solvers[i];
            if (i == 0 && !sv.cur.empty())       // brute force: the route it is checking right now
                for (size_t k = 0; k < sv.cur.size(); ++k)
                    thick(va, P(sv.cur[k]), P(sv.cur[(k + 1) % sv.cur.size()]), 1, sf::Color(130, 130, 130));
            const Tour& t = sv.bestTour.empty() ? sv.cur : sv.bestTour;
            bool closed = (int)t.size() == map->n;
            for (size_t k = 0; k + (closed ? 0 : 1) < t.size(); ++k)
                thick(va, P(t[k]), P(t[(k + 1) % t.size()]), 2.5f, COLORS[i]);
            win.draw(va);
            for (int c = 0; c < map->n; ++c) {
                sf::CircleShape dot(n > 100 ? 2.5f : 4);
                dot.setOrigin({dot.getRadius(), dot.getRadius()});
                dot.setPosition(P(c));
                win.draw(dot);
            }
            if (hasFont) {
                sf::Text name(font, sv.name(), 20);
                name.setFillColor(COLORS[i]);
                name.setPosition({px + 10, py + 8});
                win.draw(name);
                std::string info = sv.bestLen < INF ? fmt(sv.bestLen, 0) + " km" : "...";
                info += "    " + timeStr(used[i]) + (sv.done ? "  done" : "");
                if (i == 0 && !sv.done)
                    info += "    " + fmt(100.0 * sv.work / static_cast<const BruteForce&>(sv).total, 6) + "% checked";
                sf::Text stats(font, info, 17);
                stats.setFillColor(sf::Color(220, 220, 220));
                stats.setPosition({px + 10, py + ph - 30});
                win.draw(stats);
            }
        }
        if (hasFont) {
            sf::Text help(font, std::to_string(n) + " cities  |  Space pause  N new map  Up/Down cities  R restart", 15);
            help.setFillColor(sf::Color(130, 130, 130));
            help.setPosition({10, 838});
            win.draw(help);
        }
        win.display();
    }
}
