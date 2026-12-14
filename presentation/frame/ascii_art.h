#pragma once
/*!
 * @file ascii_art.h
 * @brief 字で描いた絵の画面（死亡時の墓・勝利の画面）の見分け方。コア側の変換と画面側の写しの両方が使う。
 * @details 2026-12-14（気づいたこと「死亡時の墓のアスキーアートが崩れる」）。
 * 墓の絵は記号の位置そのものが意味を持つので、文書として組み直す（行の頭の空白を詰める・語をセルへ割る・
 * 記号だけの行を飾りの線として捨てる・行の両端の `|` を空白にする）と崩れる。
 * この判定に当たった画面は、変換（`interpret_modern_content`）が原作の行を桁どおりに運ぶ区画（`term_row`）にし、
 * 飾りの線を消す処理（`erase_old_menu_chrome`）は字を変えない。
 *
 * 当てる絵（どれも墓石の形。屋根の `/ \`・側面の `| |`・地面の `____`）:
 *  - 変愚・短愚・幻想蛮怒・TOband・Frox の `dead.txt`／`dead_j.txt`、Angband の `dead.txt`、Umoria の `death_tomb.txt`
 *  - Rogue 3.6・5.4 の `rip.c`、RogueClone2 の `score.c`（`killed_by`）
 * 次の 3 つがそろったときだけ絵と見なす（ヘルプの表・罫線の箱・地図には 3 つともそろう形が無い）。
 *  1. 同じ行の中で `/` の右に `\` がある行（屋根）が 3 行以上
 *  2. 最初の字が `|`（`*|` も可）で、その右にもう 1 つ `|` がある行（側面）が 3 行以上
 *  3. `_` が 4 つ以上続く行（地面か屋根の上の縁）か、`-` が 8 つ以上続く行（RogueClone2 の上の縁）がある
 */
#include <string>
#include <vector>
namespace presentation {
inline bool ascii_art_screen(const std::vector<std::string> &lines) {
    int roof=0,sides=0;bool ground=false;
    for(const auto &line:lines) {
        const auto slash=line.find('/');
        if(slash!=std::string::npos&&line.find('\\',slash+1)!=std::string::npos)++roof;
        const auto first=line.find_first_not_of(' ');
        if(first!=std::string::npos) {
            size_t side=first;
            if(line[side]=='*'&&side+1<line.size())++side;
            if(line[side]=='|'&&line.find('|',side+1)!=std::string::npos)++sides;
        }
        if(line.find("____")!=std::string::npos||line.find("--------")!=std::string::npos)ground=true;
    }
    return roof>=3&&sides>=3&&ground;
}
}
