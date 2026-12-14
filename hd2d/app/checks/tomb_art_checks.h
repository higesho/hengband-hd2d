#pragma once
/*!
 * @file tomb_art_checks.h
 * @brief 死亡時の墓（字の絵）の画面の検査（2026-12-14。気づいたこと「死亡時の墓のアスキーアートが崩れる」）。**コアは起こさない。**
 * @details `HD2D_TOMB_ART_CHECK=<絵の出力先> HD2D_TOMB_ART_FIXTURE=<画面の JSON> HengbandHd2d.exe --ui-check`。
 * 画面の JSON は `tools/gate/tomb_art_fixture.py` が、各コアの墓の絵（絵のファイルと原作ソース）と原作の字の置き方から作る。
 * 1 つの画面ごとに次を見る。
 *  1. 本物の組み立て（`NativeModernMenu::capture()`。全コアのアダプタが通る共通の変換）に通すと、本文が
 *     **原作の行を桁どおりに運ぶ区画（`term_row`）だけ**になり、区画の語を桁の位置へ戻すと原作の行と 1 字も違わない。
 *     入力の行（Umoria の記録のファイル名）は本文に入らない。
 *  2. 飾りの線を消す処理（`modern_menu_text`。新しい UI で写しを描くとき）が字を変えない。
 *  3. 新しい UI の 3 つの見た目（A・B・C）で描くと、同じ桁の語は同じ x に置かれる（字送りに関係なくそろう）。絵を書き出す。
 * 直す前（文書として組み直していた版）は 1 で落ちる（行の頭の空白が詰まり、語がセルへ割れ、記号だけの行が捨てられる）。
 */
#include "bridge/native_modern.h"
#include "app/app_support.h"
#include "app/checks/check_support.h"
#include "ui/menu_chrome.h"
#include "ui/modern_store_ui.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>
namespace hd2d {
namespace tomb_art_check {
//! 区画（`term_row`）の語を桁の位置へ戻して、行の字に組み直す。全角は 2 桁。
inline std::map<int,std::string> rebuild(const std::vector<ModernBlock> &content) {
    std::map<int,std::string> rows;
    for(const auto &block:content) {
        if(block.kind!="term_row")continue;
        const int row=std::atoi(block.title.c_str());
        std::string line;int column=0;
        for(const auto &cell:block.cells) {
            const int col=std::atoi(cell.label.c_str());
            if(col<column)return {}; // 語が重なる＝桁が壊れている
            line.append(std::size_t(col-column),' ');
            line+=cell.text;
            const auto measured=cell.text+" "; // 末尾が全角の語も幅を正しく数えるため、半角の字を 1 つ足して頭の桁を測る
            column=col+presentation::modern_byte_column(measured,cell.text.size()+1)-1;
        }
        rows[row]=line;
    }
    return rows;
}
inline std::string rstrip(std::string s) {while(!s.empty()&&s.back()==' ')s.pop_back();return s;}
} // namespace tomb_art_check

inline int run_tomb_art_checks(const AppOptions &options,const char *directory) {
    using namespace tomb_art_check;
    const char *fixture=std::getenv("HD2D_TOMB_ART_FIXTURE");
    if(!fixture){std::fprintf(stderr,"tomb art: HD2D_TOMB_ART_FIXTURE が無い（tools/gate/tomb_art_fixture.py で作る）\n");return 1;}
    std::ifstream in{std::filesystem::u8path(fixture)};
    if(!in){std::fprintf(stderr,"tomb art: 読めない: %s\n",fixture);return 1;}
    nlohmann::json doc;try{in>>doc;}catch(const std::exception &e){std::fprintf(stderr,"tomb art: JSON が壊れている: %s\n",e.what());return 1;}
    std::filesystem::create_directories(std::filesystem::u8path(directory));
    if(SDL_Init(SDL_INIT_VIDEO)!=0)return 1;
    AppOptions capture=options;capture.gl_probe_only=true;capture.window_w=1360;capture.window_h=900;
    Window window;std::string err;
    if(!create_window(capture,window,err)){std::fprintf(stderr,"%s\n",err.c_str());SDL_Quit();return 1;}
    UiPaint paint;TextOverlay text;
    if(!paint.init(err)||!text.init(18,err)){std::fprintf(stderr,"%s\n",err.c_str());SDL_Quit();return 1;}
    int width=0,height=0;SDL_GL_GetDrawableSize(window.window,&width,&height);
    UiLayout layout;layout.screen_w=width;layout.screen_h=height;layout.cell_w=text.cell_w();layout.cell_h=text.cell_h();layout.content={0,0,width,height};layout.scene=layout.content;
    int passed=0,failed=0;
    const auto check=[&](bool ok,const std::string &name,const char *what){
        if(ok)++passed;else{++failed;std::fprintf(stderr,"FAIL %s: %s\n",name.c_str(),what);}
    };
    for(const auto &c:doc.at("cases")) {
        const std::string name=c.at("name").get<std::string>();
        const auto lines=c.at("lines").get<std::vector<std::string>>();
        GameFrame f;f.menu_open=true;f.pre_game_menu=true;f.game_over=c.value("game_over",false);f.cells.emplace_back();
        for(size_t i=0;i<lines.size();++i){TermMirrorLine l;l.source_row=int(i);l.text_utf8=lines[i];f.menu_term_lines.push_back(std::move(l));}
        int input_row=-1;
        if(c.contains("text")) {
            input_row=c["text"].at("row").get<int>();
            f.text_input_active=true;f.menu_term_curs_row=input_row;f.menu_term_curs_col=c["text"].at("col").get<int>();
        }
        if(c.contains("cursor")) {
            const auto &k=c["cursor"];MenuChoice cursor;cursor.line_index=k.at("row").get<int>();
            const auto &line=lines[size_t(cursor.line_index)];
            cursor.span_begin=int(presentation::modern_column_byte(line,k.at("col").get<int>()));
            cursor.span_len=std::min(k.at("len").get<int>(),int(line.size())-cursor.span_begin);cursor.key=k.at("key").get<int>();
            f.menu_core_cursor=cursor;f.menu_core_cursors.push_back(cursor);
        }
        presentation::NativeModernMenu menu;menu.set_enabled(true);menu.set_language(c.at("language").get<std::string>());
        menu.set_document_profile(c.at("profile").get<std::string>());menu.set_title(c.at("title").get<std::string>());menu.capture(f);
        f.modern.revision=1;
        if(c.value("kind",std::string("tomb"))=="map") {
            // 地図の上の問い。窓にはなるが、本文（地図の字）は空になる。
            check(!f.modern.stage.empty(),name,"新しい UI の窓にならない");
            check(f.modern.content.empty()&&f.modern.body.empty(),name,"地図の字が窓の本文に入った");
            check(presentation::main_map_screen(lines),name,"地図の画面と見分けられない");
            continue;
        }
        check(!presentation::main_map_screen(lines),name,"墓の画面を地図と見分けた");
        // 1. 本文が原作の行を桁どおりに運ぶ
        const auto &content=f.modern.content;
        check(!f.modern.stage.empty(),name,"新しい UI の窓にならない");
        check(!content.empty()&&std::all_of(content.begin(),content.end(),[](const auto &b){return b.kind=="term_row";}),name,
            "本文が桁どおりの区画（term_row）だけになっていない（文書として組み直された）");
        const auto rows=rebuild(content);
        bool same=!rows.empty();
        for(size_t i=0;i<lines.size()&&same;++i) {
            const auto want=int(i)==input_row?std::string():rstrip(lines[i]);
            const auto it=rows.find(int(i));
            const auto got=it==rows.end()?std::string():rstrip(it->second);
            if(got!=want){same=false;std::fprintf(stderr,"  %s 行 %zu\n    原作: [%s]\n    窓  : [%s]\n",name.c_str(),i,want.c_str(),got.c_str());}
        }
        check(same,name,"語を桁へ戻した行が原作の行と違う");
        // 2. 飾りの線を消す処理が字を変えない
        const auto shown=modern_menu_text(f);
        bool kept=shown.size()==lines.size();
        for(size_t i=0;kept&&i<lines.size();++i)if(shown[i]!=lines[i]){kept=false;std::fprintf(stderr,"  %s 行 %zu が [%s] に変わった\n",name.c_str(),i,shown[i].c_str());}
        check(kept,name,"飾りの線を消す処理（modern_menu_text）が字を変えた");
        // 3. 描くと同じ桁の語が同じ x に並ぶ
        for(int theme=0;theme<3;++theme) {
            ModernStoreUi ui;ui.sync(f,true);
            gl::glViewport(0,0,width,height);gl::glClearColor(.018f,.025f,.035f,1);gl::glClear(gl::GL_COLOR_BUFFER_BIT);paint.begin(width,height);text.begin(width,height);
            ui.draw(paint,text,layout,f,theme);paint.flush();text.flush();
            const auto error=gl::drain_gl_errors();check(error.empty(),name,"GL のエラー");
            const std::string file=(std::filesystem::u8path(directory)/(name+"-"+char('A'+theme)+".bmp")).string();
            check(save_framebuffer_bmp(file,width,height),name,"絵を書き出せない");
            // 語の並び（区画の順）と描いた字の並び（同じ順に積まれる）を突き合わせ、桁ごとの x を集める
            std::vector<std::pair<int,const std::string*>> words;
            for(const auto &block:content)for(const auto &cell:block.cells)words.push_back({std::atoi(cell.label.c_str()),&cell.text});
            std::map<int,int> x_of_col;bool aligned=true;size_t w=0;int painted=0;
            // 本文の前に描かれる左の一覧の字（項目名）が本文の語と同じ字のことがある（Angband の「Information」）。
            // 本文の最初の 2 語が続けて描かれた所から突き合わせる。
            const auto &cells=ui.painted_content();size_t start=0;
            while(start+1<cells.size()&&!(words.size()>1&&cells[start].text==*words[0].second&&cells[start+1].text==*words[1].second))++start;
            for(size_t ci=start;ci<cells.size();++ci) {
                const auto &cell=cells[ci];
                size_t found_at=w;while(found_at<words.size()&&*words[found_at].second!=cell.text)++found_at;
                if(found_at==words.size())continue; // 窓の題・左の行など、本文でない字
                w=found_at;
                const int col=words[w].first;++w;++painted;
                const auto found=x_of_col.find(col);
                if(found==x_of_col.end())x_of_col[col]=cell.rect.x;
                else if(found->second!=cell.rect.x){aligned=false;std::fprintf(stderr,"  %s %c: 桁 %d の語「%s」の x が %d（ほかは %d）\n",name.c_str(),'A'+theme,col,cell.text.c_str(),cell.rect.x,found->second);}
            }
            if(std::getenv("HD2D_TOMB_ART_DUMP")&&!aligned)for(const auto &cell:ui.painted_content())std::fprintf(stderr,"    描いた字 x=%d y=%d [%s]\n",cell.rect.x,cell.rect.y,cell.text.c_str());
            check(painted>0,name,"区画の語が 1 つも描かれていない");
            check(aligned,name,"同じ桁の語が同じ x に並ばない");
            ui.shutdown();
        }
    }
    SDL_Quit();
    std::printf("tomb art checks: %d passed, %d failed\n",passed,failed);
    return failed==0?0:1;
}
} // namespace hd2d
