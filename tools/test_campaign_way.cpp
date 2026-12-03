// The host of tools/test_campaign_way.py: lays out campaigns' map pages with src/LocoFix/campaign_way.h, as the
// game does, and prints them. Arguments: pairs of a campaign's folder name and its number of places.
//   P <name> <places> <page> <tries> <free 1/0> <count>    a page
//   p <x> <y>                                             its points in order
//   w <x> <y>                                             its way, finely sampled
//   d <x> <y>                                             the line's dots as the game draws them
//   t <x> <y>                                             each point's tip (190 x 14): its left and top
#include "../src/LocoFix/campaign_way.h"

#include <cstdio>
#include <cstdlib>

constexpr double TIP_W = 190, TIP_H = 14;   // tools/test_campaign_way.py TIP

int main(int argc, char** argv) {
    using namespace campaign_way;
    for (int a = 1; a + 1 < argc; a += 2) {
        const std::string name = argv[a];
        const int places = std::atoi(argv[a + 1]);
        const int per = per_page(places);
        for (int page = 0; page < pages_of(places); ++page) {
            const int count = (std::max)(0, (std::min)(per, places - page * per));
            std::vector<PointF> pts, way;
            int tries = 0;
            bool free = true;
            if (count == 1) pts.push_back({0, 0});
            else if (count > 1) free = free_page(name, page, count, pts, way, tries);
            std::printf("P %s %d %d %d %d %d\n", name.c_str(), places, page, tries, free ? 1 : 0, count);
            for (const PointF& p : pts) std::printf("p %.2f %.2f\n", p.x, p.y);
            for (const PointF& p : way) std::printf("w %.2f %.2f\n", p.x, p.y);
            const std::vector<PointF> dots = line_dots(way, pts);
            for (const PointF& p : dots) std::printf("d %.0f %.0f\n", p.x, p.y);
            static const double FIELD[4] = {-186, -80, 186, 92};   // campaigns.cpp campaigns_tip_place
            for (size_t i = 0; i < pts.size(); ++i) {   // a long tip (Polish "Misja 10: jeszcze nie zrobiona")
                const PointF t = tip_place(pts, dots, i, TIP_W, TIP_H, FIELD);
                std::printf("t %.2f %.2f\n", t.x, t.y);
            }
        }
    }
    std::fprintf(stderr, "rejected: walk %d radius %d straight %d area %d cover %d gap %d points %d end %d\n", g_rejected[0], g_rejected[1],
                 g_rejected[2], g_rejected[3], g_rejected[4], g_rejected[5], g_rejected[6], g_rejected[7]);
    return 0;
}
