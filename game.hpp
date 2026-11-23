#pragma once
#include <algorithm>
#include <array>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace buckshot {
enum class Item { Glass, Beer, Cuffs, Saw, Cigarettes };
inline const std::array<std::string, 5> names{
    "放大鏡", "啤酒", "手銬", "手鋸", "香菸"};
struct Player {
    int hp = 2;
    std::vector<Item> items;
    std::optional<bool> known;
};
// This is the only data passed into AI decision making. No hidden shell order.
struct Observation {
    int hp, enemy_hp, max_hp, live, blank;
    bool saw, enemy_cuffed;
    std::optional<bool> known;
    std::vector<Item> items;
};
struct Action {
    enum Kind { ShootSelf, ShootEnemy, UseItem, Quit } kind;
    Item item = Item::Glass;
};
inline bool has(const std::vector<Item>& items, Item i) {
    return std::find(items.begin(), items.end(), i) != items.end();
}
inline Action decide(const Observation& o) {
    if (o.hp < o.max_hp && has(o.items, Item::Cigarettes))
        return {Action::UseItem, Item::Cigarettes};
    const auto known = o.known.has_value() ? o.known
        : o.live == 0 ? std::optional<bool>(false)
        : o.blank == 0 ? std::optional<bool>(true) : std::nullopt;
    if (!known.has_value() && has(o.items, Item::Glass))
        return {Action::UseItem, Item::Glass};
    if (known == true) {
        if (!o.saw && o.enemy_hp > 1 && has(o.items, Item::Saw))
            return {Action::UseItem, Item::Saw};
        if (!o.enemy_cuffed && o.enemy_hp > (o.saw ? 2 : 1)
            && has(o.items, Item::Cuffs))
            return {Action::UseItem, Item::Cuffs};
        return {Action::ShootEnemy};
    }
    if (known == false) return {Action::ShootSelf};
    // Conservative baseline: unknown shots target the opponent.
    return {Action::ShootEnemy};
}

class Game {
    std::mt19937 rng_;
    std::vector<bool> shells_;
    std::array<Player, 2> players_;
    std::array<bool, 2> cuffed_{false, false};
    bool saw_ = false;
    int turn_ = 0, round_ = 1, max_hp_ = 2;
    bool over_ = false, won_ = false;
    std::vector<std::string> log_;
    std::string who(int p) const { return p == 0 ? "你" : "莊家"; }
    void note(std::string s) {
        log_.push_back(std::move(s));
        if (log_.size() > 9) log_.erase(log_.begin());
    }
    void load() {
        const int n = std::uniform_int_distribution<int>(2, 8)(rng_);
        const int live = n / 2 + (n % 2 ? std::uniform_int_distribution<int>(0, 1)(rng_) : 0);
        shells_.assign(n, false);
        std::fill_n(shells_.begin(), live, true);
        std::shuffle(shells_.begin(), shells_.end(), rng_);
        for (auto& p : players_) {
            p.known.reset();
            if (round_ > 1) {
                const int count = std::uniform_int_distribution<int>(2, 5)(rng_);
                for (int i = 0; i < count && p.items.size() < 8; ++i)
                    p.items.push_back(static_cast<Item>(std::uniform_int_distribution<int>(0, 4)(rng_)));
            }
        }
        turn_ = 0;
        saw_ = false;
        note("重新裝填：" + std::to_string(live) + " 實彈、" + std::to_string(n - live) + " 空包彈。");
    }
    void reset_round() {
        max_hp_ = round_ * 2;
        cuffed_ = {false, false};
        saw_ = false;
        for (auto& p : players_) p = Player{max_hp_, {}, std::nullopt};
        note("第 " + std::to_string(round_) + " 局開始。");
        load();
    }
    void consumed() {
        shells_.erase(shells_.begin());
        for (auto& p : players_) p.known.reset();
        saw_ = false;
    }
public:
    explicit Game(unsigned seed = std::random_device{}()) : rng_(seed) { reset_round(); }
    bool over() const { return over_; }
    bool won() const { return won_; }
    int turn() const { return turn_; }
    int round() const { return round_; }
    const Player& player(int p) const { return players_.at(p); }
    const std::vector<std::string>& log() const { return log_; }
    Observation observe(int p) const {
        const int live = static_cast<int>(std::count(shells_.begin(), shells_.end(), true));
        return {players_.at(p).hp, players_.at(1-p).hp, max_hp_, live,
            static_cast<int>(shells_.size()) - live, saw_, cuffed_[1-p],
            players_.at(p).known, players_.at(p).items};
    }
    // Caller validates the Discord user's identity; engine validates game legality.
    void act(int p, Action a) {
        if (over_ || p != turn_) throw std::runtime_error("目前無法進行此操作。");
        auto& self = players_[p];
        if (a.kind == Action::Quit) {
            over_ = true;
            won_ = p == 1;
            note(who(p) + "放棄對局。");
            return;
        }
        if (a.kind == Action::UseItem) {
            auto it = std::find(self.items.begin(), self.items.end(), a.item);
            if (it == self.items.end()) throw std::runtime_error("沒有這個道具。");
            if (a.item == Item::Cuffs && cuffed_[1-p]) throw std::runtime_error("對手已被手銬限制。");
            if (a.item == Item::Saw && saw_) throw std::runtime_error("目前已啟用手鋸。");
            if (a.item == Item::Cigarettes && self.hp == max_hp_) throw std::runtime_error("血量已滿。");
            if (a.item == Item::Glass && self.known.has_value()) throw std::runtime_error("已知道目前子彈。");
            self.items.erase(it);
            note(who(p) + "使用了" + names[static_cast<int>(a.item)] + "。");
            switch (a.item) {
                case Item::Glass: self.known = shells_.front(); break;
                case Item::Cuffs: cuffed_[1-p] = true; break;
                case Item::Saw: saw_ = true; break;
                case Item::Cigarettes: ++self.hp; break;
                case Item::Beer: {
                    note(std::string("退掉了") + (shells_.front() ? "實彈。" : "空包彈。"));
                    consumed();
                    if (shells_.empty()) load();
                    break;
                }
            }
            return;
        }
        const bool live = shells_.front();
        const int target = a.kind == Action::ShootSelf ? p : 1-p;
        const int damage = live ? (saw_ ? 2 : 1) : 0;
        players_[target].hp = std::max(0, players_[target].hp - damage);
        note(who(p) + "朝" + who(target) + "開槍：" + (live ? "實彈" : "空包彈")
            + "，傷害 " + std::to_string(damage) + "。");
        consumed();
        if (players_[target].hp == 0) {
            if (target == 0 || round_ == 3) {
                over_ = true;
                won_ = target == 1;
                note(won_ ? "你贏得三局對戰！" : "對局結束，莊家獲勝。");
            } else {
                ++round_;
                reset_round();
            }
            return;
        }
        if (!(target == p && !live)) {
            if (cuffed_[1-p]) {
                cuffed_[1-p] = false;
                note(who(1-p) + "被跳過一次行動。");
            } else turn_ = 1-p;
        }
        if (shells_.empty()) load();
    }
    void run_dealer() {
        // Each legal item consumes inventory, each shot consumes a shell.
        while (!over_ && turn_ == 1) act(1, decide(observe(1)));
    }
};
} // namespace buckshot
