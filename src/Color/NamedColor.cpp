#include <grain/Color/NamedColor.hpp>

#include <cctype>
#include <string>

namespace Grain {

namespace {

const std::vector<NamedColor::Entry>& gretagMacbethData() {
    static const std::vector<NamedColor::Entry> chart = {
        {"Dark Skin",       {0.3703669795f, 0.2464789807f, 0.2012359808f}},
        {"Light Skin",      {0.7181048295f, 0.5002517739f, 0.4264286259f}},
        {"Blue Sky",        {0.2908522164f, 0.4041199359f, 0.5455558099f}},
        {"Foliage",         {0.287083238f,  0.3506675822f, 0.1866178378f}},
        {"Blue Flower",     {0.429983978f,  0.4224307622f, 0.6352178225f}},
        {"Bluish Green",    {0.3301289387f, 0.6994888228f, 0.6090943771f}},
        {"Orange",          {0.8287937743f, 0.3982452125f, 0.1195696956f}},
        {"Purplish Blue",   {0.2046540017f, 0.2802319371f, 0.6117189288f}},
        {"Moderate Red",    {0.7061417563f, 0.2324101625f, 0.3085069047f}},
        {"Purple",          {0.2864881361f, 0.1649195087f, 0.3436026551f}},
        {"Yellow Green",    {0.5679865721f, 0.6955214771f, 0.1538872358f}},
        {"Orange Yellow",   {0.8646066987f, 0.562371252f,  0.0726482033f}},
        {"Blue",            {0.1029068437f, 0.1827878233f, 0.5125047684f}},
        {"Green",           {0.2364995804f, 0.5215075914f, 0.2120088502f}},
        {"Red",             {0.6238193332f, 0.1143205921f, 0.1691004807f}},
        {"Yellow",          {0.9103074693f, 0.7318379492f, 0.0f}},
        {"Magenta",         {0.6817425803f, 0.236255436f,  0.5257190814f}},
        {"Cyan",            {0.0f, 0.4640421149f, 0.6058594644f}},
        {"White 9.5",       {0.9507591363f, 0.9519798581f, 0.9390554665f}},
        {"Neutral 8",       {0.739360647f,  0.7474631876f, 0.7482719158f}},
        {"Neutral 6.5",     {0.563057908f,  0.5717860685f, 0.573540856f}},
        {"Neutral 5",       {0.3977111467f, 0.3996337835f, 0.4010986496f}},
        {"Neutral 3.5",     {0.25506981f,   0.260639353f,  0.2667887388f}},
        {"Black 2",         {0.1434958419f, 0.1454947738f, 0.149797818f}},
    };
    return chart;
}

const std::vector<NamedColor::Entry>& crayolaData() {
    static const std::vector<NamedColor::Entry> chart = {
        {"Red",               Color::fromRGBA32(0xC91111FF)}, {"Red Orange",  Color::fromRGBA32(0xD84E09FF)}, {"Orange",        Color::fromRGBA32(0xFF8000FF)},
        {"Yellow",            Color::fromRGBA32(0xF6EB20FF)}, {"Yellow Green", Color::fromRGBA32(0x51C201FF)}, {"Green",        Color::fromRGBA32(0x1C8E0DFF)},
        {"Sky Blue",          Color::fromRGBA32(0x09C5F4FF)}, {"Blue",          Color::fromRGBA32(0x2862B9FF)}, {"Violet (Purple)", Color::fromRGBA32(0x7E44BCFF)},
        {"White",             Color::fromRGBA32(0xFFFFFFFF)}, {"Brown",         Color::fromRGBA32(0x943F07FF)}, {"Black",        Color::fromRGBA32(0x000000FF)},
        {"Aqua Green",        Color::fromRGBA32(0x5BD2C0FF)}, {"Golden Yellow", Color::fromRGBA32(0xF6E120FF)}, {"Gray",         Color::fromRGBA32(0x808080FF)},
        {"Jade Green",        Color::fromRGBA32(0x7E9156FF)}, {"Light Blue",    Color::fromRGBA32(0x83AFDBFF)}, {"Magenta",      Color::fromRGBA32(0xF863CBFF)},
        {"Mahogany",          Color::fromRGBA32(0xB44848FF)}, {"Peach",         Color::fromRGBA32(0xF5D4B4FF)}, {"Pink",         Color::fromRGBA32(0xFCA8CCFF)},
        {"Tan",               Color::fromRGBA32(0xCC8454FF)}, {"Light Brown",   Color::fromRGBA32(0xBF6A1FFF)}, {"Yellow Orange", Color::fromRGBA32(0xFD9800FF)},
        {"Bronze Yellow",     Color::fromRGBA32(0xA78B00FF)}, {"Cool Gray",     Color::fromRGBA32(0x788193FF)}, {"Dark Brown",   Color::fromRGBA32(0x514E49FF)},
        {"Green Blue",        Color::fromRGBA32(0x098FABFF)}, {"Lemon Yellow",  Color::fromRGBA32(0xF4FA9FFF)}, {"Light Orange", Color::fromRGBA32(0xFED8B1FF)},
        {"Maroon",            Color::fromRGBA32(0xA32E12FF)}, {"Pine Green",    Color::fromRGBA32(0x007872FF)}, {"Raspberry",    Color::fromRGBA32(0xAA0570FF)},
        {"Salmon",            Color::fromRGBA32(0xFFD3CBFF)}, {"Slate",         Color::fromRGBA32(0x7C7C99FF)}, {"Turquoise",    Color::fromRGBA32(0x17BFDDFF)},
        {"Bubble Gum",        Color::fromRGBA32(0xFFC1CCFF)}, {"Cerulean",      Color::fromRGBA32(0x006A93FF)}, {"Gold",         Color::fromRGBA32(0x867200FF)},
        {"Harvest Gold",      Color::fromRGBA32(0xE2B631FF)}, {"Lime Green",    Color::fromRGBA32(0x6EEB6EFF)}, {"Mango",        Color::fromRGBA32(0xFFC800FF)},
        {"Mauve",             Color::fromRGBA32(0xCC99BAFF)}, {"Navy Blue",     Color::fromRGBA32(0x00003BFF)}, {"Orchid",       Color::fromRGBA32(0xBC6CACFF)},
        {"Pale Rose",         Color::fromRGBA32(0xDCCCD7FF)}, {"Sand",          Color::fromRGBA32(0xEBE1C2FF)}, {"Silver",       Color::fromRGBA32(0xA6AAAEFF)},
        {"Taupe",             Color::fromRGBA32(0xB99685FF)}, {"Teal",          Color::fromRGBA32(0x0086A7FF)}, {"Amethyst",     Color::fromRGBA32(0x9966CCFF)},
        {"Auro Metal Saurus", Color::fromRGBA32(0x6E7F80FF)}, {"Baby Blue",     Color::fromRGBA32(0x0070FFFF)}, {"Ball Blue",    Color::fromRGBA32(0x21ABCDFF)},
        {"Dollar Bill",       Color::fromRGBA32(0x85BB65FF)}, {"Electric Green", Color::fromRGBA32(0x32CD32FF)}, {"Guppie Green", Color::fromRGBA32(0x00FF7FFF)},
        {"Meat Brown",        Color::fromRGBA32(0xE5B73BFF)}, {"Platinum",      Color::fromRGBA32(0xE2E3E4FF)}, {"Rose Red",     Color::fromRGBA32(0xFF007FFF)},
        {"Sandstorm",         Color::fromRGBA32(0xECD540FF)}, {"Spiro Disco Ball", Color::fromRGBA32(0x0FC0FCFF)}, {"Toolbox",   Color::fromRGBA32(0x746CC0FF)},
        {"UFO Green",         Color::fromRGBA32(0x3CD070FF)},
    };
    return chart;
}

} // namespace

auto NamedColor::gretagMacbeth() -> const std::vector<Entry>& {
    return gretagMacbethData();
}

auto NamedColor::crayola() -> const std::vector<Entry>& {
    return crayolaData();
}

} // namespace Grain
