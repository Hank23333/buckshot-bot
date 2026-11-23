#include "game.hpp"
#include <iostream>
#include <set>

using namespace buckshot;
void check(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}
int main() {
    std::set<Item> coverage;
    int wins = 0, losses = 0, self_blanks = 0, cuffs = 0, doubled = 0;
    for (unsigned seed = 0; seed < 3000; ++seed) {
        Game g(seed), replay(seed);
        int steps = 0;
        while (!g.over()) {
            check(++steps < 5000, "nonterminating game");
            const int p = g.turn(), round = g.round();
            const auto before = g.observe(p);
            check(before.live + before.blank >= 1, "empty chamber");
            check(before.hp > 0 && before.hp <= before.max_hp, "invalid HP");
            check(before.items.size() <= 8, "inventory overflow");
            check(g.observe(1-p).live == before.live, "public count differs");
            try {
                g.act(1-p, {Action::ShootEnemy});
                check(false, "wrong turn accepted");
            } catch (const std::runtime_error& e) {
                check(std::string(e.what()) == "目前無法進行此操作。", "wrong turn error");
            }
            auto a = decide(before);
            // Exercise beer as well as AI's preferred actions.
            if (steps % 3 == 0 && has(before.items, Item::Beer)) a = {Action::UseItem, Item::Beer};
            g.act(p, a);
            replay.act(p, a);
            check(g.log() == replay.log() && g.turn() == replay.turn(), "seed replay mismatch");
            if (a.kind == Action::UseItem) {
                coverage.insert(a.item);
                if (a.item == Item::Glass) check(g.observe(p).known.has_value(), "glass missing knowledge");
                if (a.item == Item::Saw) check(g.observe(p).saw, "saw not enabled");
                if (a.item == Item::Cuffs) check(g.observe(p).enemy_cuffed, "cuffs not enabled");
                if (a.item == Item::Cigarettes) check(g.observe(p).hp == before.hp + 1, "healing incorrect");
            }
            if ((a.kind == Action::ShootSelf || a.kind == Action::ShootEnemy)
                && !g.over() && g.round() == round) {
                const auto after = g.observe(p);
                const bool live = before.hp != after.hp || before.enemy_hp != after.enemy_hp;
                const int expected_damage = live ? (before.saw ? 2 : 1) : 0;
                if (a.kind == Action::ShootSelf) {
                    check(before.hp - after.hp == expected_damage, "self damage incorrect");
                    if (!live && before.live + before.blank > 1) {
                        ++self_blanks;
                        check(g.turn() == p, "blank self shot lost turn");
                        check(after.enemy_cuffed == before.enemy_cuffed, "blank consumed cuffs");
                    }
                } else check(before.enemy_hp - after.enemy_hp == expected_damage, "enemy damage incorrect");
                if (live && before.saw) ++doubled;
                check(!after.saw, "saw survived shot");
                check(!after.known.has_value(), "knowledge survived shot");
                if (before.live + before.blank > 1) {
                    check(after.live == before.live - (live ? 1 : 0), "live counter incorrect");
                    check(after.blank == before.blank - (live ? 0 : 1), "blank counter incorrect");
                    if (!(a.kind == Action::ShootSelf && !live)) {
                        check(g.turn() == (before.enemy_cuffed ? p : 1-p), "turn transition incorrect");
                        if (before.enemy_cuffed) { ++cuffs; check(!after.enemy_cuffed, "cuffs not released"); }
                    }
                }
            }
        }
        if (g.won()) ++wins; else ++losses;
        try { g.act(g.turn(), {Action::ShootEnemy}); check(false, "finished game accepted action"); }
        catch (const std::runtime_error& e) { check(std::string(e.what()) == "目前無法進行此操作。", "finished error"); }
    }
    check(coverage.size() == 5, "not all items exercised");
    check(wins && losses && self_blanks && cuffs && doubled, "missing scenario coverage");
    Game quit(1);
    quit.act(0, {Action::Quit});
    check(quit.over() && !quit.won(), "quit did not lose");
    std::cout << "PASS: 3000 deterministic games; all 5 items; wins=" << wins
        << ", losses=" << losses << ", self blanks=" << self_blanks
        << ", cuff skips=" << cuffs << ", doubled shots=" << doubled << '\n';
}
