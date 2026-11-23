#include "game.hpp"
#include <dpp/dpp.h>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <map>
#include <mutex>
#include <sstream>

using namespace buckshot;
using Clock = std::chrono::steady_clock;
struct Session {
    uint64_t owner;
    uint64_t revision = 0;
    Game game;
    Clock::time_point touched = Clock::now();
};

dpp::message board(uint64_t id, const Session& s) {
    const auto& g = s.game;
    const auto o = g.observe(0);
    std::string text = "**BUCKSHOT — 第 " + std::to_string(g.round()) + " 局**\n"
        + "你：" + std::to_string(o.hp) + " HP｜莊家：" + std::to_string(o.enemy_hp) + " HP\n"
        + "剩餘：" + std::to_string(o.live) + " 實彈、" + std::to_string(o.blank) + " 空包彈\n";
    for (int p = 0; p < 2; ++p) {
        text += p == 0 ? "你的道具：" : "莊家道具：";
        for (auto item : g.player(p).items) text += names[static_cast<int>(item)] + " ";
        text += "\n";
    }
    if (o.known.has_value()) text += std::string("🔍 目前子彈：") + (*o.known ? "實彈\n" : "空包彈\n");
    text += o.saw ? "手鋸加倍已啟用。\n" : "";
    text += o.enemy_cuffed ? "莊家受到手銬限制。\n" : "";
    text += "\n**最近戰況**\n";
    for (const auto& line : g.log()) text += line + "\n";
    if (!g.over()) text += "\n輪到你。閒置 10 分鐘後失效。";
    dpp::message m(text);
    if (g.over()) return m;
    const auto prefix = "bs:" + std::to_string(id) + ":" + std::to_string(s.revision) + ":";
    auto button = [&](std::string label, std::string action, bool disabled = false) {
        return dpp::component().set_type(dpp::cot_button).set_label(label)
            .set_style(dpp::cos_secondary).set_id(prefix + action).set_disabled(disabled);
    };
    dpp::component shots;
    shots.add_component(button("朝莊家開槍", "enemy"));
    shots.add_component(button("朝自己開槍", "self"));
    shots.add_component(button("放棄", "quit"));
    m.add_component(shots);
    dpp::component items;
    for (int i = 0; i < 5; ++i) {
        const auto item = static_cast<Item>(i);
        bool disabled = !has(o.items, item)
            || (item == Item::Glass && o.known.has_value())
            || (item == Item::Saw && o.saw)
            || (item == Item::Cuffs && o.enemy_cuffed)
            || (item == Item::Cigarettes && o.hp == o.max_hp);
        items.add_component(button(names[i], "item" + std::to_string(i), disabled));
    }
    m.add_component(items);
    return m;
}

int main() {
    const char* token = std::getenv("DISCORD_TOKEN");
    if (!token || !*token) { std::cerr << "Set DISCORD_TOKEN first.\n"; return 1; }
    dpp::cluster bot(token);
    bot.on_log(dpp::utility::cout_logger());
    std::mutex mutex;
    std::map<uint64_t, Session> sessions;
    auto cleanup = [&] {
        const auto now = Clock::now();
        for (auto it = sessions.begin(); it != sessions.end();) {
            if (now - it->second.touched > std::chrono::minutes(10)) it = sessions.erase(it);
            else ++it;
        }
    };
    bot.on_ready([&](const dpp::ready_t&) {
        if (dpp::run_once<struct register_commands>()) {
            dpp::slashcommand command("buckshot", "開始玩家對莊家的霰彈輪盤", bot.me.id);
            if (const char* guild = std::getenv("DISCORD_GUILD_ID"))
                bot.guild_command_create(command, dpp::snowflake(guild));
            else bot.global_command_create(command);
        }
    });
    bot.on_slashcommand([&](const dpp::slashcommand_t& event) {
        if (event.command.get_command_name() != "buckshot") return;
        std::lock_guard<std::mutex> lock(mutex);
        cleanup();
        const uint64_t owner = event.command.get_issuing_user().id;
        // Starting a fresh session explicitly replaces this user's previous one.
        for (auto it = sessions.begin(); it != sessions.end();) {
            if (it->second.owner == owner) it = sessions.erase(it); else ++it;
        }
        const uint64_t id = event.command.id;
        auto [it, inserted] = sessions.emplace(id, Session{owner});
        (void)inserted;
        // Entire board is private, so magnifier knowledge stays private too.
        event.reply(board(id, it->second).set_flags(dpp::m_ephemeral));
    });
    bot.on_button_click([&](const dpp::button_click_t& event) {
        if (event.custom_id.rfind("bs:", 0) != 0) return;
        auto error = [&](const std::string& text) {
            event.reply(dpp::message(text).set_flags(dpp::m_ephemeral));
        };
        try {
            std::istringstream input(event.custom_id.substr(3));
            uint64_t id, revision;
            char separator;
            std::string action;
            if (!(input >> id >> separator) || separator != ':'
                || !(input >> revision >> separator) || separator != ':'
                || !std::getline(input, action)) { error("無效操作。"); return; }
            std::lock_guard<std::mutex> lock(mutex);
            cleanup();
            auto it = sessions.find(id);
            if (it == sessions.end()) { error("對局已逾時或 Bot 已重新啟動。請輸入 /buckshot。"); return; }
            auto& session = it->second;
            if (session.owner != static_cast<uint64_t>(event.command.get_issuing_user().id)) {
                error("這不是你的對局。"); return;
            }
            if (session.revision != revision) { error("此按鈕已過期，請使用最新戰局。"); return; }
            Action a{Action::ShootEnemy};
            if (action == "self") a.kind = Action::ShootSelf;
            else if (action == "quit") a.kind = Action::Quit;
            else if (action.size() == 5 && action.substr(0,4) == "item"
                && action[4] >= '0' && action[4] <= '4')
                a = {Action::UseItem, static_cast<Item>(action[4] - '0')};
            else if (action != "enemy") { error("未知操作。"); return; }
            session.game.act(0, a);
            session.game.run_dealer();
            ++session.revision;
            session.touched = Clock::now();
            event.reply(dpp::ir_update_message, board(id, session));
            if (session.game.over()) sessions.erase(it);
        } catch (const std::exception& e) { error(e.what()); }
    });
    bot.start(dpp::st_wait);
}
