#include "language.hpp"
#include "../sdk/hud-timer-dev.1/iceborn_hud_timer.h"
#include "../sdk/hud-timer-dev.2/iceborn_extended_effects.h"

namespace meter {
namespace {
struct MenuText {
    std::wstring_view key;
    std::array<const wchar_t*,LanguageCount-1> text;
};
constexpr MenuText menu[]{
#include "localized_ui.inc"
};
using Names=std::array<const wchar_t*,LanguageCount>;
struct MonsterText {
    int species;
    std::string_view wireName;
    Names text;
};
constexpr MonsterText monsters[]{
#include "localized_monsters.inc"
};
constexpr Names items[]{
#include "localized_items.inc"
};
constexpr Names statuses[]{
#include "localized_status.inc"
};
static_assert(std::size(statuses)==ICEBORN_STATUS_COUNT);
unsigned column(){return static_cast<unsigned>(currentLanguage());}
}

const wchar_t* uiText(const wchar_t* source) {
    const std::wstring_view key(source);
    const auto it=std::lower_bound(std::begin(menu),std::end(menu),key,
        [](const MenuText& row,std::wstring_view value){return row.key<value;});
    if(it==std::end(menu) || it->key!=key)return source;
    const auto lang=currentLanguage();
    return it->text[static_cast<unsigned>(lang==Language::SpanishLatinAmerica?Language::Spanish:lang)];
}
const wchar_t* localizedSpecies(int id) {
    const auto it=std::lower_bound(std::begin(monsters),std::end(monsters),id,
        [](const MonsterText& row,int value){return row.species<value;});
    return it!=std::end(monsters) && it->species==id?it->text[column()]:nullptr;
}
const wchar_t* localizedHealthName(std::string_view label) {
    for(const auto& row:monsters)if(row.wireName==label)return row.text[column()];
    return nullptr;
}
const wchar_t* localizedTimer(unsigned effect) {
    if(effect>=ICEBORN_STATUS_FIRST && effect<ICEBORN_STATUS_FIRST+ICEBORN_STATUS_COUNT)
        return statuses[effect-ICEBORN_STATUS_FIRST][column()];
    constexpr unsigned firstTool=4,firstItem=firstTool+ICEBORN_TOOL_COUNT;
    static_assert(std::size(items)==firstItem+ICEBORN_HOT_DRINK-ICEBORN_DASH_JUICE+1);
    if(effect>=ICEBORN_TOOL_FIRST && effect<ICEBORN_TOOL_FIRST+ICEBORN_TOOL_COUNT)
        return items[firstTool+effect-ICEBORN_TOOL_FIRST][column()];
    if(effect>=ICEBORN_DASH_JUICE && effect<=ICEBORN_HOT_DRINK)
        return items[firstItem+effect-ICEBORN_DASH_JUICE][column()];
    switch(effect) {
    case ICEBORN_MIGHT_SEED:return items[0][column()];
    case ICEBORN_ROCKSTEADY:return items[1][column()];
    case ICEBORN_TEMPORAL:return items[2][column()];
    case ICEBORN_DEMON_POWDER:return items[3][column()];
    default:return nullptr;
    }
}
}
