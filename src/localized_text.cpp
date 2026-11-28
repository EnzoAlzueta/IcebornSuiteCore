#include "language.hpp"
#include "../sdk/timer-dev.1/iceborn_timer.h"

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
    switch(effect) {
    case ICEBORN_MIGHT_SEED:return items[0][column()];
    case ICEBORN_ROCKSTEADY:return items[1][column()];
    case ICEBORN_TEMPORAL:return items[2][column()];
    default:return nullptr;
    }
}
}
