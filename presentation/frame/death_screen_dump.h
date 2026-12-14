#pragma once
/*!
 * @file death_screen_dump.h
 * @brief 死んだ直後の「画面を保存しますか？」を、遊んでいるときと同じ地図の上の小さな問いにする。
 * @details 原作（変愚・短愚・幻想蛮怒・TOband）は、死んだ瞬間の画面（左のステータス欄と地図）の上に
 * 問いを 1 行出すだけである（短愚の `player-damage.cpp` の `input_check_strict(…"画面を保存しますか？"…)`）。
 * HD2D の「画面」は死んだ瞬間の 3D の画面なので、大きな窓で覆わずに地図を見せたまま問いの欄だけを出し、
 * 「はい」なら画面側がその 3D の画面を PNG で保存して、コアへは「いいえ」を送る（原作の字の書き出しは走らせない）。
 * 決めたこと 2026-12-14「地図を見せて問いだけ」「3D の画像だけ」。
 * 各コアのアダプタが、フレームの問いの欄を組んだ後・新しい UI の窓を組む前に `present_death_screen_dump` を呼ぶ。
 */
#include "frame/game_frame.h"

#include <string>

namespace presentation {

//! 死んだ後に出ている「画面を保存しますか？」（英語は "Dump the screen?"）か。
inline bool death_screen_dump_prompt(const GameFrame &frame)
{
    if (!frame.game_over || frame.prompt.choices.empty()) {
        return false;
    }
    const std::string &text = frame.prompt.text_utf8;
    // u8 で書く：コアによっては字の定数を CP932 で組む（幻想蛮怒）ので、ただの "…" では UTF-8 の本文と食い違う。
    return (text.find(reinterpret_cast<const char *>(u8"画面を保存しますか")) != std::string::npos) || (text.find("Dump the screen?") != std::string::npos);
}

/*!
 * @brief 当たれば、フレームを「地図の上の小さな問い」に直す。
 * @return 直したら true（呼び手はこのフレームで新しい UI の窓を組まない）。
 */
inline bool present_death_screen_dump(GameFrame &frame)
{
    if (!death_screen_dump_prompt(frame)) {
        return false;
    }
    // 地図を描かせる（`pre_game_menu` が真だと画面側は地図を消して字の画面を全面に出す）。死んだことは `game_over` が持つ。
    frame.pre_game_menu = false;
    frame.menu_open = false;
    frame.menu_term_lines.clear();
    frame.menu_choices.clear();
    frame.menu_core_cursors.clear();
    frame.awaiting_command = false;
    frame.prompt.lightweight = true;
    frame.prompt.capture_screen = true;
    frame.prompt.line_index = -1;
    return true;
}

} // namespace presentation
