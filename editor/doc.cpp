#include "doc.h"
#include "icons.h"
#include <set>
#include <map>
#include <ctype.h>

namespace Doc {

// ============================================================ schema
#define P_(k, en, ru, kind, def, mn, mx, st, o, oru, cond) { k, en, ru, kind, def, mn, mx, st, o, oru, cond }
#define P_BOOL(k, en, ru, def) P_(k, en, ru, PK_Bool, def, 0, 0, 0, 0, 0, 0)
#define P_FLOAT(k, en, ru, def, mn, mx, st) P_(k, en, ru, PK_Float, def, mn, mx, st, 0, 0, 0)
#define P_INT(k, en, ru, def, mn, mx) P_(k, en, ru, PK_Int, def, mn, mx, 1, 0, 0, 0)
#define P_TEXT(k, en, ru, def) P_(k, en, ru, PK_Text, 0, 0, 0, 0, def, 0, 0)
#define P_ENUM(k, en, ru, def, o, oru) P_(k, en, ru, PK_Enum, def, 0, 0, 0, o, oru, 0)
#define P_COL(k, en, ru, def) P_(k, en, ru, PK_Color, 0, 0, 0, 0, def, 0, 0)
#define P_COLOPT(k, en, ru) P_(k, en, ru, PK_ColorOpt, 0, 0, 0, 0, 0, 0, 0)
#define P_VAR(k, en, ru, type) P_(k, en, ru, PK_Var, 0, 0, 0, 0, type, 0, 0)
#define P_KIND(k, en, ru, kind) P_(k, en, ru, kind, 0, 0, 0, 0, 0, 0, 0)
#define COUNT(a) (int)(sizeof(a) / sizeof(a[0]))

#define APPEAR_EN "None|Fade|Scale|Slide up|Slide down|Slide left|Slide right"
#define APPEAR_RU "Нет|Проявление|Масштаб|Сдвиг вверх|Сдвиг вниз|Сдвиг влево|Сдвиг вправо"
#define P_LABEL(def) P_TEXT("label", "Label", "Надпись", def)

static const Prop kWindow[] = {
    P_TEXT("title", "Title", "Заголовок", "Window"),
    P_FLOAT("x", "X", "X", 60, 0, 0, 1), P_FLOAT("y", "Y", "Y", 60, 0, 0, 1), P_FLOAT("w", "Width", "Ширина", 360, 16, 4000, 1), P_FLOAT("h", "Height", "Высота", 300, 16, 4000, 1),
    P_BOOL("center", "Center on screen", "По центру экрана", 0),
    P_VAR("openVar", "Visibility variable", "Переменная видимости", "bool?"), P_BOOL("closable", "Close button", "Кнопка закрытия", 0),
    P_FLOAT("bgAlpha", "Background opacity (-1 = theme)", "Непрозрачность фона (-1 = тема)", -1, -1, 1, 0.05),
};
static const Prop kWindowFlags[] = {
    P_BOOL("noTitleBar", "No title bar", "Без заголовка", 0), P_BOOL("noResize", "No resize", "Без изменения размера", 0), P_BOOL("noMove", "No move", "Не перемещать", 0),
    P_BOOL("noCollapse", "No collapse", "Не сворачивать", 0), P_BOOL("noScrollbar", "No scrollbar", "Без полосы прокрутки", 0), P_BOOL("autoResize", "Auto size", "Авторазмер", 0),
    P_BOOL("noBackground", "No background", "Без фона", 0), P_BOOL("noBringToFront", "Stay behind", "Не поднимать наверх", 0),
};
static const Prop kWindowFx[] = {
    P_ENUM("wfxOpen", "Open animation", "Анимация открытия", 0, APPEAR_EN, APPEAR_RU),
    P_("wfxOpenDur", "Duration, s", "Длительность, с", PK_Float, 0.25, 0, 3, 0.01, 0, 0, "wfxOpen!=0"), P_("wfxOpenDist", "Distance", "Смещение", PK_Float, 40, 0, 400, 1, 0, 0, "wfxOpen!=0"),
    P_("wfxOpenEase", "Easing", "Кривая", PK_Ease, 0, 0, 0, 0, 0, 0, "wfxOpen!=0"),
    P_BOOL("wfxShadow", "Shadow", "Тень", 0),
    P_("wfxShadowCol", "Shadow colour", "Цвет тени", PK_Color, 0, 0, 0, 0, "#0000008c", 0, "wfxShadow=1"), P_("wfxShadowSize", "Shadow size", "Размер тени", PK_Float, 24, 0, 120, 1, 0, 0, "wfxShadow=1"),
    P_("wfxShadowX", "Shadow offset X", "Смещение тени X", PK_Float, 0, -80, 80, 1, 0, 0, "wfxShadow=1"), P_("wfxShadowY", "Shadow offset Y", "Смещение тени Y", PK_Float, 6, -80, 80, 1, 0, 0, "wfxShadow=1"),
    P_BOOL("wfxGrad", "Gradient background", "Градиентный фон", 0),
    P_("wfxGradA", "Gradient start", "Начало градиента", PK_Color, 0, 0, 0, 0, "#1e1e3cff", 0, "wfxGrad=1"), P_("wfxGradB", "Gradient end", "Конец градиента", PK_Color, 0, 0, 0, 0, "#0f0f19ff", 0, "wfxGrad=1"),
    P_("wfxGradAngle", "Angle", "Угол", PK_Float, 90, 0, 360, 1, 0, 0, "wfxGrad=1"), P_("wfxGradSpeed", "Rotation speed", "Скорость вращения", PK_Float, 0, -360, 360, 1, 0, 0, "wfxGrad=1"),
    P_BOOL("wfxBorder", "Animated gradient border", "Анимированная рамка", 0),
    P_("wfxBorderA", "Border colour 1", "Цвет рамки 1", PK_Color, 0, 0, 0, 0, "#5a82ffff", 0, "wfxBorder=1"), P_("wfxBorderB", "Border colour 2", "Цвет рамки 2", PK_Color, 0, 0, 0, 0, "#c850ffff", 0, "wfxBorder=1"),
    P_("wfxBorderThick", "Thickness", "Толщина", PK_Float, 1.5, 0.5, 12, 0.1, 0, 0, "wfxBorder=1"), P_("wfxBorderSpeed", "Speed", "Скорость", PK_Float, 60, -720, 720, 1, 0, 0, "wfxBorder=1"),
    P_BOOL("wfxParticles", "Particles", "Частицы", 0),
    P_("wfxPCount", "Count", "Количество", PK_Int, 40, 0, 400, 1, 0, 0, "wfxParticles=1"), P_("wfxPCol", "Colour", "Цвет", PK_Color, 0, 0, 0, 0, "#ffffff5a", 0, "wfxParticles=1"),
    P_("wfxPSpeed", "Speed", "Скорость", PK_Float, 18, 0, 300, 1, 0, 0, "wfxParticles=1"), P_("wfxPSize", "Size", "Размер", PK_Float, 1.8, 0.5, 12, 0.1, 0, 0, "wfxParticles=1"),
    P_("wfxPLinks", "Connect with lines", "Соединять линиями", PK_Bool, 1, 0, 0, 0, 0, 0, "wfxParticles=1"), P_("wfxPLinkDist", "Line distance", "Дистанция линий", PK_Float, 80, 10, 400, 1, 0, 0, "wfxParticles=1"),
    P_BOOL("wfxTopLine", "Accent line under the title", "Акцентная линия под заголовком", 0),
    P_("wfxTopA", "Line colour 1", "Цвет линии 1", PK_Color, 0, 0, 0, 0, "#5a82ffff", 0, "wfxTopLine=1"), P_("wfxTopB", "Line colour 2", "Цвет линии 2", PK_Color, 0, 0, 0, 0, "#c850ffff", 0, "wfxTopLine=1"),
    P_("wfxTopH", "Line height", "Высота линии", PK_Float, 2, 1, 12, 0.5, 0, 0, "wfxTopLine=1"),
};
static const Prop kChild[] = { P_BOOL("border", "Border", "Рамка", 1), P_BOOL("noScrollbar", "No scrollbar", "Без полосы прокрутки", 0), P_BOOL("hScroll", "Horizontal scroll", "Горизонтальная прокрутка", 0) };
static const Prop kRow[] = { P_FLOAT("spacing", "Spacing (-1 = theme)", "Отступ (-1 = тема)", -1, -1, 200, 1) };
static const Prop kTabBar[] = { P_BOOL("reorder", "Reorderable", "Перетаскивание вкладок", 0), P_BOOL("scroll", "Scroll when crowded", "Прокрутка при нехватке места", 0) };
static const Prop kTabItem[] = { P_LABEL("Tab") };
static const Prop kNavTabs[] = {
    P_VAR("var", "Selected page variable", "Переменная страницы", "int"), P_BOOL("vertical", "Vertical (sidebar)", "Вертикально (сайдбар)", 1),
    P_("navSize", "Sidebar width", "Ширина сайдбара", PK_Float, 140, 40, 600, 1, 0, 0, "vertical=1"), P_("navH", "Bar height (0 = auto)", "Высота панели (0 = авто)", PK_Float, 0, 0, 200, 1, 0, 0, "vertical=0"),
    P_FLOAT("itemH", "Item height (0 = auto)", "Высота пункта (0 = авто)", 0, 0, 200, 1),
    P_ENUM("navKind", "Selection style", "Стиль выделения", 0, "Pill|Indicator|Filled", "Плашка|Индикатор|Заливка"), P_COLOPT("accent", "Accent colour", "Акцентный цвет"),
    P_FLOAT("rounding", "Rounding (-1 = theme)", "Скругление (-1 = тема)", -1, -1, 40, 0.5), P_FLOAT("dur", "Selection animation, s", "Анимация выделения, с", 0.22, 0, 2, 0.01),
    P_KIND("ease", "Selection easing", "Кривая выделения", PK_Ease), P_BOOL("pageBorder", "Page border", "Рамка страницы", 0),
    P_ENUM("pageAnim", "Page transition", "Переход страниц", 0, APPEAR_EN, APPEAR_RU),
    P_("pageAnimDur", "Transition duration, s", "Длительность перехода, с", PK_Float, 0.25, 0, 3, 0.01, 0, 0, "pageAnim!=0"), P_("pageDist", "Transition distance", "Смещение перехода", PK_Float, 24, 0, 300, 1, 0, 0, "pageAnim!=0"),
    P_("pageEase", "Transition easing", "Кривая перехода", PK_Ease, 0, 0, 0, 0, 0, 0, "pageAnim!=0"),
};
static const Prop kPage[] = { P_LABEL("Page") };
static const Prop kHeader[] = { P_LABEL("Header"), P_BOOL("open", "Open by default", "Открыт по умолчанию", 1) };
static const Prop kTree[] = { P_LABEL("Tree node"), P_BOOL("open", "Open by default", "Открыт по умолчанию", 1), P_BOOL("framed", "Framed", "С фоном", 0) };
static const Prop kTable[] = {
    P_INT("columns", "Columns", "Колонки", 2, 1, 32), P_KIND("items", "Column headers", "Заголовки колонок", PK_Items), P_BOOL("borders", "Borders", "Рамки", 1), P_BOOL("rowBg", "Striped rows", "Чередование строк", 0),
    P_BOOL("resizable", "Resizable", "Изменяемые колонки", 0), P_BOOL("stretch", "Equal widths", "Равная ширина", 1),
};
static const Prop kPopup[] = { P_TEXT("popupId", "Popup name", "Имя попапа", "popup"), P_BOOL("modal", "Modal", "Модальный", 0) };
static const Prop kMenu[] = { P_LABEL("Menu") };
static const Prop kMenuItem[] = { P_LABEL("Item"), P_TEXT("shortcut", "Shortcut text", "Текст справа", ""), P_VAR("var", "Check variable", "Переменная галочки", "bool?") };
static const Prop kText[] = {
    P_KIND("text", "Text", "Текст", PK_MText), P_ENUM("kind", "Kind", "Вид", 0, "Normal|Wrapped|Disabled|Bullet", "Обычный|С переносом|Приглушённый|Маркер"),
    P_BOOL("colored", "Custom colour", "Свой цвет", 0), P_("color", "Colour", "Цвет", PK_Color, 0, 0, 0, 0, "#ffffffff", 0, "colored=1"),
    P_ENUM("tfx", "Text effect", "Эффект текста", 0, "None|Gradient|Rainbow|Glow|Shadow|Typewriter|Wave|Pulse", "Нет|Градиент|Радуга|Свечение|Тень|Печатная машинка|Волна|Пульс"),
    P_("tfxA", "Effect colour 1", "Цвет эффекта 1", PK_ColorOpt, 0, 0, 0, 0, 0, 0, "tfx!=0"), P_("tfxB", "Effect colour 2", "Цвет эффекта 2", PK_ColorOpt, 0, 0, 0, 0, 0, 0, "tfx!=0"),
    P_("tfxSpeed", "Effect speed", "Скорость эффекта", PK_Float, 1, 0, 10, 0.05, 0, 0, "tfx!=0"),
};
static const Prop kButton[] = {
    P_LABEL("Button"), P_ENUM("variant", "Style", "Стиль", 0, "Default|Small|Gradient|Outline|Ghost", "Обычная|Маленькая|Градиент|Контур|Прозрачная"),
    P_("colA", "Colour 1", "Цвет 1", PK_ColorOpt, 0, 0, 0, 0, 0, 0, "variant>1"), P_("colB", "Colour 2", "Цвет 2", PK_ColorOpt, 0, 0, 0, 0, 0, 0, "variant=2"),
    P_("gradAngle", "Gradient angle", "Угол градиента", PK_Float, 0, 0, 360, 1, 0, 0, "variant=2"), P_("rounding", "Rounding (-1 = theme)", "Скругление (-1 = тема)", PK_Float, -1, -1, 60, 0.5, 0, 0, "variant>1"),
};
static const Prop kCheckbox[] = {
    P_LABEL("Checkbox"), P_VAR("var", "Variable", "Переменная", "bool"), P_ENUM("variant", "Style", "Стиль", 0, "Standard|Animated", "Стандартный|Анимированный"),
    P_("accent", "Accent colour", "Акцентный цвет", PK_ColorOpt, 0, 0, 0, 0, 0, 0, "variant=1"),
};
static const Prop kToggle[] = {
    P_LABEL("Toggle"), P_VAR("var", "Variable", "Переменная", "bool"), P_BOOL("labelLeft", "Label on the left", "Надпись слева", 0),
    P_FLOAT("tw", "Switch width (0 = auto)", "Ширина (0 = авто)", 0, 0, 200, 1), P_FLOAT("th", "Switch height (0 = auto)", "Высота (0 = авто)", 0, 0, 100, 1),
    P_COLOPT("colOn", "On colour", "Цвет вкл."), P_COLOPT("colOff", "Off colour", "Цвет выкл."), P_COLOPT("colKnob", "Knob colour", "Цвет ручки"),
    P_FLOAT("dur", "Animation, s", "Анимация, с", 0.18, 0, 2, 0.01), P_KIND("ease", "Easing", "Кривая", PK_Ease),
};
static const Prop kRadio[] = { P_LABEL("Option"), P_VAR("var", "Variable", "Переменная", "int"), P_INT("value", "Value", "Значение", 0, 0, 0) };
#define MODERN_SLIDER \
    P_ENUM("variant", "Style", "Стиль", 0, "Standard|Modern", "Стандартный|Современный"), \
    P_("colA", "Fill colour 1", "Цвет заливки 1", PK_ColorOpt, 0, 0, 0, 0, 0, 0, "variant=1"), P_("colB", "Fill colour 2", "Цвет заливки 2", PK_ColorOpt, 0, 0, 0, 0, 0, 0, "variant=1"), \
    P_("trackH", "Track height", "Высота дорожки", PK_Float, 5, 1, 40, 0.5, 0, 0, "variant=1"), P_("knobR", "Knob radius", "Радиус ручки", PK_Float, 8, 2, 40, 0.5, 0, 0, "variant=1"), \
    P_("showValue", "Show value", "Показывать значение", PK_Bool, 1, 0, 0, 0, 0, 0, "variant=1")
static const Prop kSliderFloat[] = { P_LABEL("Slider"), P_VAR("var", "Variable", "Переменная", "float"), P_FLOAT("min", "Min", "Мин.", 0, 0, 0, 0.1), P_FLOAT("max", "Max", "Макс.", 1, 0, 0, 0.1), P_TEXT("fmt", "Format", "Формат", "%.2f"), MODERN_SLIDER };
static const Prop kSliderInt[] = { P_LABEL("Slider"), P_VAR("var", "Variable", "Переменная", "int"), P_INT("min", "Min", "Мин.", 0, 0, 0), P_INT("max", "Max", "Макс.", 100, 0, 0), P_TEXT("fmt", "Format", "Формат", "%d"), MODERN_SLIDER };
static const Prop kDragFloat[] = { P_LABEL("Drag"), P_VAR("var", "Variable", "Переменная", "float"), P_FLOAT("speed", "Speed", "Скорость", 0.1, 0, 1000, 0.01), P_FLOAT("min", "Min", "Мин.", 0, 0, 0, 0.1), P_FLOAT("max", "Max (0 = no limit)", "Макс. (0 = без лимита)", 0, 0, 0, 0.1), P_TEXT("fmt", "Format", "Формат", "%.2f") };
static const Prop kDragInt[] = { P_LABEL("Drag"), P_VAR("var", "Variable", "Переменная", "int"), P_FLOAT("speed", "Speed", "Скорость", 1, 0, 1000, 0.1), P_INT("min", "Min", "Мин.", 0, 0, 0), P_INT("max", "Max (0 = no limit)", "Макс. (0 = без лимита)", 0, 0, 0), P_TEXT("fmt", "Format", "Формат", "%d") };
static const Prop kInputText[] = { P_LABEL("Input"), P_VAR("var", "Variable", "Переменная", "string"), P_TEXT("hint", "Hint", "Подсказка", ""), P_BOOL("password", "Password", "Пароль", 0), P_BOOL("multiline", "Multiline", "Многострочный", 0), P_INT("maxLen", "Buffer size", "Размер буфера", 128, 2, 4096) };
static const Prop kInputInt[] = { P_LABEL("Number"), P_VAR("var", "Variable", "Переменная", "int"), P_INT("step", "Step", "Шаг", 1, 0, 0) };
static const Prop kInputFloat[] = { P_LABEL("Number"), P_VAR("var", "Variable", "Переменная", "float"), P_FLOAT("step", "Step (0 = no buttons)", "Шаг (0 = без кнопок)", 0, 0, 0, 0.1), P_TEXT("fmt", "Format", "Формат", "%.3f") };
static const Prop kCombo[] = { P_LABEL("Combo"), P_VAR("var", "Variable", "Переменная", "int"), P_KIND("items", "Items", "Пункты", PK_Items) };
static const Prop kListBox[] = { P_LABEL("List"), P_VAR("var", "Variable", "Переменная", "int"), P_KIND("items", "Items", "Пункты", PK_Items), P_INT("rows", "Visible rows", "Видимых строк", 4, 1, 40) };
static const Prop kColorEdit[] = { P_LABEL("Colour"), P_VAR("var", "Variable", "Переменная", "color"), P_BOOL("picker", "Inline picker", "Встроенная палитра", 0), P_BOOL("noInputs", "Swatch only", "Только образец", 0), P_BOOL("noLabel", "Hide label", "Скрыть надпись", 0), P_BOOL("alphaCh", "Alpha channel", "Альфа-канал", 1) };
static const Prop kProgress[] = {
    P_VAR("var", "Variable (0..1)", "Переменная (0..1)", "float?"), P_FLOAT("value", "Value without variable", "Значение без переменной", 0.6, 0, 1, 0.01), P_TEXT("overlay", "Overlay text", "Текст поверх", ""),
    P_ENUM("variant", "Style", "Стиль", 0, "Standard|Modern", "Стандартный|Современный"), P_("noText", "Hide percentage", "Скрыть проценты", PK_Bool, 0, 0, 0, 0, 0, 0, "variant=0"),
    P_("colA", "Colour 1", "Цвет 1", PK_ColorOpt, 0, 0, 0, 0, 0, 0, "variant=1"), P_("colB", "Colour 2", "Цвет 2", PK_ColorOpt, 0, 0, 0, 0, 0, 0, "variant=1"),
    P_("rounding", "Rounding (-1 = pill)", "Скругление (-1 = капсула)", PK_Float, -1, -1, 40, 0.5, 0, 0, "variant=1"), P_("stripes", "Animated stripes", "Анимированные полосы", PK_Bool, 0, 0, 0, 0, 0, 0, "variant=1"),
};
static const Prop kSeparator[] = { P_TEXT("text", "Text (optional)", "Текст (необязательно)", "") };
static const Prop kSelectable[] = { P_LABEL("Selectable"), P_VAR("var", "Variable", "Переменная", "bool") };
static const Prop kImage[] = { P_KIND("src", "Image", "Изображение", PK_Image), P_COL("tint", "Tint", "Оттенок", "#ffffffff"), P_FLOAT("rounding", "Rounding", "Скругление", 0, 0, 200, 0.5) };
static const Prop kSegmented[] = { P_VAR("var", "Variable", "Переменная", "int"), P_KIND("items", "Items", "Пункты", PK_Items), P_COLOPT("accent", "Accent colour", "Акцентный цвет") };
static const Prop kSpinner[] = { P_FLOAT("radius", "Radius", "Радиус", 10, 2, 200, 0.5), P_FLOAT("thick", "Thickness", "Толщина", 3, 0.5, 40, 0.5), P_COLOPT("color", "Colour", "Цвет"), P_FLOAT("speed", "Speed", "Скорость", 1, 0, 10, 0.05) };
static const Prop kBadge[] = { P_TEXT("text", "Text", "Текст", "NEW"), P_COLOPT("bg", "Background", "Фон"), P_COLOPT("fg", "Text colour", "Цвет текста"), P_FLOAT("rounding", "Rounding (-1 = pill)", "Скругление (-1 = капсула)", -1, -1, 40, 0.5) };
static const Prop kPlot[] = { P_LABEL(""), P_ENUM("kind", "Kind", "Вид", 0, "Lines|Histogram", "Линии|Гистограмма"), P_ENUM("source", "Demo data", "Демо-данные", 0, "Sine|Noise|Saw", "Синус|Шум|Пила"), P_INT("count", "Points", "Точек", 48, 2, 64), P_FLOAT("speed", "Speed", "Скорость", 1, 0, 10, 0.05) };
static const Prop kDraw[] = { P_KIND("shapes", "Shapes", "Фигуры", PK_Shapes) };
static const Prop kCode[] = { P_TEXT("label", "Name", "Название", "code"), P_KIND("lua", "Lua (runs live)", "Lua (работает сразу)", PK_Lua), P_KIND("cpp", "C++ (export only)", "C++ (только экспорт)", PK_Cpp) };

static const Prop kLayout[] = {
    P_BOOL("sameLine", "Same line as previous", "В одной строке с предыдущим", 0),
    P_("slOffset", "Offset from left (0 = auto)", "Отступ слева (0 = авто)", PK_Float, 0, 0, 2000, 1, 0, 0, "sameLine=1"), P_("slSpacing", "Spacing (-1 = theme)", "Интервал (-1 = тема)", PK_Float, -1, -1, 400, 1, 0, 0, "sameLine=1"),
    P_("w", "Width (0 = auto, -1 = fill)", "Ширина (0 = авто, -1 = вся)", PK_Float, 0, -2000, 4000, 1, 0, 0, "@w"), P_("h", "Height (0 = auto)", "Высота (0 = авто)", PK_Float, 0, -2000, 4000, 1, 0, 0, "@h"),
    P_ENUM("align", "Align", "Выравнивание", 0, "Left|Center|Right", "Слева|По центру|Справа"),
    P_FLOAT("indent", "Indent", "Отступ слева", 0, -400, 400, 1), P_FLOAT("gapTop", "Gap above", "Отступ сверху", 0, 0, 400, 1),
    P_BOOL("posAbs", "Absolute position", "Абсолютная позиция", 0), P_("x", "X", "X", PK_Float, 0, 0, 0, 1, 0, 0, "posAbs=1"), P_("y", "Y", "Y", PK_Float, 0, 0, 0, 1, 0, 0, "posAbs=1"),
};
static const Prop kBehavior[] = {
    P_KIND("cond", "Visible when", "Виден, когда", PK_Cond), P_KIND("disabledCond", "Disabled when", "Отключён, когда", PK_Cond), P_TEXT("tooltip", "Tooltip", "Подсказка", ""),
};
static const Prop kWindowBehavior[] = { P_KIND("cond", "Visible when", "Видно, когда", PK_Cond) };
static const Prop kStyle[] = { P_FLOAT("alpha", "Opacity", "Непрозрачность", 1, 0, 1, 0.01), P_KIND("font", "Font", "Шрифт", PK_Font) };
static const Prop kFx[] = {
    P_BOOL("fxOn", "Own animation settings", "Свои настройки анимации", 0),
    P_("fxOff", "Ignore the theme animation", "Игнорировать анимацию темы", PK_Bool, 0, 0, 0, 0, 0, 0, "fxOn=0"),
    P_("fxSmooth", "Smooth hover colours", "Плавная смена цвета", PK_Bool, 1, 0, 0, 0, 0, 0, "fxOn=1"), P_("fxHoverDur", "Hover duration, s", "Длительность наведения, с", PK_Float, 0.15, 0, 2, 0.01, 0, 0, "fxOn=1"),
    P_("fxEase", "Hover easing", "Кривая наведения", PK_Ease, 0, 0, 0, 0, 0, 0, "fxOn=1"),
    P_("fxHoverScale", "Scale on hover", "Масштаб при наведении", PK_Float, 1, 0.5, 1.5, 0.01, 0, 0, "fxOn=1"), P_("fxPressScale", "Scale when pressed", "Масштаб при нажатии", PK_Float, 1, 0.5, 1.5, 0.01, 0, 0, "fxOn=1"),
    P_("fxGlow", "Glow", "Свечение", PK_Bool, 0, 0, 0, 0, 0, 0, "fxOn=1"), P_("fxGlowHover", "Glow only on hover", "Свечение только при наведении", PK_Bool, 0, 0, 0, 0, 0, 0, "fxGlow=1"),
    P_("fxGlowCol", "Glow colour", "Цвет свечения", PK_Color, 0, 0, 0, 0, "#508cffa0", 0, "fxGlow=1"), P_("fxGlowSize", "Glow size", "Размер свечения", PK_Float, 14, 0, 80, 0.5, 0, 0, "fxGlow=1"),
    P_("fxAppear", "Appear animation", "Анимация появления", PK_Enum, 0, 0, 0, 0, APPEAR_EN, APPEAR_RU, "fxOn=1"),
    P_("fxAppearDur", "Appear duration, s", "Длительность появления, с", PK_Float, 0.35, 0, 5, 0.01, 0, 0, "fxAppear!=0"), P_("fxAppearDelay", "Appear delay, s", "Задержка появления, с", PK_Float, 0, 0, 5, 0.01, 0, 0, "fxAppear!=0"),
    P_("fxAppearDist", "Appear distance", "Смещение появления", PK_Float, 18, 0, 400, 1, 0, 0, "fxAppear!=0"), P_("fxAppearEase", "Appear easing", "Кривая появления", PK_Ease, 0, 0, 0, 0, 0, 0, "fxAppear!=0"),
    P_("fxLoop", "Loop animation", "Циклическая анимация", PK_Enum, 0, 0, 0, 0, "None|Pulse|Breathe|Float|Shake|Spin", "Нет|Пульс|Дыхание|Парение|Тряска|Вращение", "fxOn=1"),
    P_("fxLoopSpeed", "Loop speed", "Скорость цикла", PK_Float, 1, 0, 10, 0.05, 0, 0, "fxLoop!=0"), P_("fxLoopAmt", "Loop amount", "Сила цикла", PK_Float, 0.5, 0, 3, 0.01, 0, 0, "fxLoop!=0"),
};
static const Prop kClick[] = {
    P_TEXT("actOpenPopup", "Open popup (name)", "Открыть попап (имя)", ""), P_BOOL("actClosePopup", "Close the current popup", "Закрыть текущий попап", 0),
    P_VAR("actToggle", "Toggle variable", "Переключить переменную", "bool?"),
    P_VAR("actSetVar", "Set variable", "Установить переменную", "int?"), P_("actSetVal", "…to value", "…в значение", PK_Int, 0, 0, 0, 1, 0, 0, "actSetVar!="),
    P_TEXT("actNotify", "Show notification", "Показать уведомление", ""), P_("actNotifyKind", "Notification kind", "Вид уведомления", PK_Enum, 0, 0, 0, 0, "Info|Success|Warning|Error", "Инфо|Успех|Внимание|Ошибка", "actNotify!="),
    P_KIND("onClickLua", "Lua on click", "Lua при нажатии", PK_Lua), P_KIND("onClickCpp", "C++ on click (export)", "C++ при нажатии (экспорт)", PK_Cpp),
};
static const Prop kChange[] = { P_KIND("onChangeLua", "Lua on change", "Lua при изменении", PK_Lua), P_KIND("onChangeCpp", "C++ on change (export)", "C++ при изменении (экспорт)", PK_Cpp) };

#define TD(type, en, ru, icon, cat, flags, var, defaults, props) { type, en, ru, icon, cat, flags, var, defaults, props, COUNT(props) }
#define TD0(type, en, ru, icon, cat, flags, var, defaults) { type, en, ru, icon, cat, flags, var, defaults, 0, 0 }
static const TypeDef kTypes[] = {
    TD("Window", "Window", "Окно", ICON_WINDOW, Cat_Container, TF_Container | TF_NoCommon, "", "{\"title\":\"Window\",\"x\":80,\"y\":80,\"w\":380,\"h\":320}", kWindow),
    TD("Child", "Panel", "Панель", ICON_OBJECT_GROUP, Cat_Container, TF_Container | TF_W | TF_H | TF_NoFx, "", "{\"h\":140}", kChild),
    TD0("Group", "Group", "Группа", ICON_LAYERS, Cat_Container, TF_Container | TF_NoFx, "", "{}"),
    TD("Row", "Row", "Строка", ICON_GRIP_LINES, Cat_Container, TF_Container | TF_NoFx, "", "{}", kRow),
    TD("NavTabs", "Sidebar / nav", "Сайдбар / навигация", ICON_COLUMNS, Cat_Container, TF_Container | TF_NoFx | TF_Change, "int", "{}", kNavTabs),
    TD("Page", "Page", "Страница", ICON_FILE, Cat_Hidden, TF_Container | TF_NoCommon, "", "{\"label\":\"Page\"}", kPage),
    TD("TabBar", "Tab bar", "Вкладки", ICON_FOLDER, Cat_Container, TF_Container | TF_NoFx, "", "{}", kTabBar),
    TD("TabItem", "Tab", "Вкладка", ICON_FILE, Cat_Hidden, TF_Container | TF_NoCommon, "", "{\"label\":\"Tab\"}", kTabItem),
    TD("Header", "Collapsing header", "Сворачиваемый блок", ICON_CARET_DOWN, Cat_Container, TF_Container, "", "{\"label\":\"Header\"}", kHeader),
    TD("Tree", "Tree node", "Узел дерева", ICON_SITEMAP, Cat_Container, TF_Container, "", "{\"label\":\"Tree node\"}", kTree),
    TD("Table", "Table", "Таблица", ICON_TABLE, Cat_Container, TF_Container | TF_W | TF_NoFx, "", "{\"columns\":2}", kTable),
    TD("Popup", "Popup", "Попап", ICON_COMMENT, Cat_Container, TF_Container | TF_NoCommon, "", "{\"popupId\":\"popup\"}", kPopup),
    TD0("MenuBar", "Menu bar", "Строка меню", ICON_BARS, Cat_Container, TF_Container | TF_NoCommon, "", "{}"),
    TD("Menu", "Menu", "Меню", ICON_LIST, Cat_Hidden, TF_Container | TF_NoCommon, "", "{\"label\":\"Menu\"}", kMenu),
    TD("MenuItem", "Menu item", "Пункт меню", ICON_ANGLE_RIGHT, Cat_Hidden, TF_Click | TF_NoCommon, "", "{\"label\":\"Item\"}", kMenuItem),

    TD("Text", "Text", "Текст", ICON_FONT, Cat_Basic, 0, "", "{\"text\":\"Text\"}", kText),
    TD("Button", "Button", "Кнопка", ICON_SQUARE_PLUS, Cat_Basic, TF_W | TF_H | TF_Click, "", "{\"label\":\"Button\"}", kButton),
    TD("Checkbox", "Checkbox", "Чекбокс", ICON_SQUARE_CHECK, Cat_Basic, TF_Change, "bool", "{\"label\":\"Checkbox\"}", kCheckbox),
    TD("Toggle", "Toggle", "Переключатель", ICON_TOGGLE, Cat_Basic, TF_Change, "bool", "{\"label\":\"Toggle\"}", kToggle),
    TD("Radio", "Radio button", "Радиокнопка", ICON_CIRCLE_DOT, Cat_Basic, TF_Change, "int", "{\"label\":\"Option\"}", kRadio),
    TD("Selectable", "Selectable", "Выбираемая строка", ICON_CHECK, Cat_Basic, TF_W | TF_H | TF_Change, "bool", "{\"label\":\"Selectable\"}", kSelectable),
    TD("Separator", "Separator", "Разделитель", ICON_MINUS, Cat_Basic, TF_NoFx, "", "{}", kSeparator),
    TD0("Spacing", "Spacing", "Отступ", ICON_ARROWS_H, Cat_Basic, TF_NoFx, "", "{}"),
    TD0("Dummy", "Empty space", "Пустое место", ICON_CROP, Cat_Basic, TF_W | TF_H | TF_NoFx, "", "{\"w\":40,\"h\":20}"),
    TD0("NewLine", "New line", "Новая строка", ICON_INDENT, Cat_Hidden, TF_NoFx, "", "{}"),

    TD("SliderFloat", "Slider (float)", "Слайдер (дробный)", ICON_SLIDERS, Cat_Input, TF_ItemW | TF_Change, "float", "{\"label\":\"Slider\"}", kSliderFloat),
    TD("SliderInt", "Slider (int)", "Слайдер (целый)", ICON_SLIDERS, Cat_Input, TF_ItemW | TF_Change, "int", "{\"label\":\"Slider\"}", kSliderInt),
    TD("DragFloat", "Drag (float)", "Drag (дробный)", ICON_ARROWS_H, Cat_Input, TF_ItemW | TF_Change, "float", "{\"label\":\"Drag\"}", kDragFloat),
    TD("DragInt", "Drag (int)", "Drag (целый)", ICON_ARROWS_H, Cat_Input, TF_ItemW | TF_Change, "int", "{\"label\":\"Drag\"}", kDragInt),
    TD("InputText", "Text input", "Поле ввода", ICON_I_CURSOR, Cat_Input, TF_ItemW | TF_H | TF_Change, "string", "{\"label\":\"Input\"}", kInputText),
    TD("InputInt", "Number input (int)", "Ввод числа (целое)", ICON_HASHTAG, Cat_Input, TF_ItemW | TF_Change, "int", "{\"label\":\"Number\"}", kInputInt),
    TD("InputFloat", "Number input (float)", "Ввод числа (дробное)", ICON_HASHTAG, Cat_Input, TF_ItemW | TF_Change, "float", "{\"label\":\"Number\"}", kInputFloat),
    TD("Combo", "Combo box", "Выпадающий список", ICON_CARET_DOWN, Cat_Input, TF_ItemW | TF_Change, "int", "{\"label\":\"Combo\",\"items\":[\"One\",\"Two\",\"Three\"]}", kCombo),
    TD("ListBox", "List box", "Список", ICON_LIST, Cat_Input, TF_ItemW | TF_Change, "int", "{\"label\":\"List\",\"items\":[\"One\",\"Two\",\"Three\"]}", kListBox),
    TD("ColorEdit", "Colour", "Цвет", ICON_DROPLET, Cat_Input, TF_ItemW | TF_Change | TF_NoFx, "color", "{\"label\":\"Colour\"}", kColorEdit),
    TD("Segmented", "Segmented control", "Сегменты", ICON_BARS_PROGRESS, Cat_Input, TF_W | TF_H | TF_Change | TF_NoFx, "int", "{\"items\":[\"One\",\"Two\",\"Three\"],\"w\":-1}", kSegmented),

    TD("Progress", "Progress bar", "Прогресс", ICON_BARS_PROGRESS, Cat_Display, TF_W | TF_H | TF_NoFx, "", "{\"value\":0.6}", kProgress),
    TD("Image", "Image", "Изображение", ICON_IMAGE, Cat_Display, TF_W | TF_H, "", "{\"w\":64,\"h\":64}", kImage),
    TD("Badge", "Badge", "Бейдж", ICON_TAG, Cat_Display, 0, "", "{\"text\":\"NEW\"}", kBadge),
    TD("Spinner", "Spinner", "Спиннер", ICON_SPINNER, Cat_Display, TF_NoFx, "", "{}", kSpinner),
    TD("Plot", "Plot", "График", ICON_CHART, Cat_Display, TF_W | TF_H | TF_NoFx, "", "{\"w\":-1,\"h\":60}", kPlot),
    TD("Draw", "Shapes", "Фигуры", ICON_SHAPES, Cat_Advanced, TF_W | TF_H, "", "{\"w\":160,\"h\":60,\"shapes\":[{\"k\":\"grad\",\"x\":0,\"y\":0,\"x2\":160,\"y2\":60,\"col\":\"#5b8cffff\",\"col2\":\"#b45cffff\",\"round\":10}]}", kDraw),
    TD("Code", "Code block", "Блок кода", ICON_CODE, Cat_Advanced, TF_NoCommon, "", "{\"label\":\"code\",\"lua\":\"imgui.text('Lua: ' .. string.format('%.1f', imgui.getTime()))\"}", kCode),
};
int TypeCount() { return COUNT(kTypes); }
const TypeDef& Type(int i) { return kTypes[i]; }
const TypeDef* FindType(const char* type) { for (int i = 0; i < COUNT(kTypes); i++) if (!strcmp(kTypes[i].type, type)) return &kTypes[i]; return 0; }
const char* CategoryName(int cat, bool ru) {
    static const char* const en[] = { "Containers", "Basic", "Input", "Display", "Advanced", "" };
    static const char* const rus[] = { "Контейнеры", "Основные", "Ввод", "Отображение", "Продвинутые", "" };
    return cat >= 0 && cat < Cat_COUNT ? (ru ? rus[cat] : en[cat]) : "";
}
void Groups(const TypeDef& t, std::vector<Group>& out) {
    out.clear();
    bool isWindow = !strcmp(t.type, "Window");
    if (t.propCount) { Group g = { "Main", "Основное", t.props, t.propCount, true }; out.push_back(g); }
    if (isWindow) {
        Group f = { "Flags", "Флаги", kWindowFlags, COUNT(kWindowFlags), false }; out.push_back(f);
        Group e = { "Effects & animation", "Эффекты и анимация", kWindowFx, COUNT(kWindowFx), true }; out.push_back(e);
        Group b = { "Behaviour", "Поведение", kWindowBehavior, COUNT(kWindowBehavior), false }; out.push_back(b);
        Group s = { "Style", "Стиль", kStyle, COUNT(kStyle), false }; out.push_back(s);
        return;
    }
    if (t.flags & TF_Click) { Group g = { "On click", "При нажатии", kClick, COUNT(kClick), false }; out.push_back(g); }
    if (t.flags & TF_Change) { Group g = { "On change", "При изменении", kChange, COUNT(kChange), false }; out.push_back(g); }
    if (t.flags & TF_NoCommon) {
        if (!strcmp(t.type, "TabItem") || !strcmp(t.type, "MenuItem") || !strcmp(t.type, "Menu")) { Group b = { "Behaviour", "Поведение", kWindowBehavior, COUNT(kWindowBehavior), false }; out.push_back(b); }
        return;
    }
    Group l = { "Layout", "Расположение", kLayout, COUNT(kLayout), false }; out.push_back(l);
    if (!(t.flags & TF_NoFx)) { Group g = { "Animation & effects", "Анимация и эффекты", kFx, COUNT(kFx), false }; out.push_back(g); }
    Group b = { "Behaviour", "Поведение", kBehavior, COUNT(kBehavior), false }; out.push_back(b);
    Group s = { "Style", "Стиль", kStyle, COUNT(kStyle), false }; out.push_back(s);
}
bool CanContain(const char* parent, const char* child) {
    if (!child) return false;
    bool cWindow = !strcmp(child, "Window");
    if (!parent) return cWindow || !strcmp(child, "Code");
    if (cWindow) return false;
    const TypeDef* pt = FindType(parent); if (!pt || !(pt->flags & TF_Container)) return false;
    bool cTab = !strcmp(child, "TabItem"), cPage = !strcmp(child, "Page"), cMenu = !strcmp(child, "Menu"), cItem = !strcmp(child, "MenuItem"), cBar = !strcmp(child, "MenuBar");
    if (!strcmp(parent, "TabBar")) return cTab;
    if (!strcmp(parent, "NavTabs")) return cPage;
    if (!strcmp(parent, "MenuBar")) return cMenu;
    if (cTab || cPage) return false;
    if (cMenu) return !strcmp(parent, "Menu");
    if (cItem) return !strcmp(parent, "Menu") || !strcmp(parent, "Popup");
    if (cBar) return !strcmp(parent, "Window");
    return true;
}
// "key=value", "key!=value", "key>value"; an empty value compares with the empty string.
bool ShowIf(const JVal& p, const char* cond) {
    if (!cond || !*cond || cond[0] == '@') return true;
    const char* op = strpbrk(cond, "=!>"); if (!op) return true;
    std::string key(cond, (size_t)(op - cond)); bool neq = *op == '!', gt = *op == '>';
    const char* val = op + (neq ? 2 : 1);
    const JVal* v = p.get(key.c_str());
    if (!*val) { bool empty = !v || (v->t == JVal::Str && v->s.empty()); return neq ? !empty : empty; }
    double want = atof(val), have = 0;
    if (v) have = v->t == JVal::Bool ? (v->b ? 1 : 0) : v->n;
    else if (key == "fxSmooth" || key == "vertical") have = 1;      // properties whose default is true
    if (gt) return have > want;
    return neq ? have != want : have == want;
}

// ============================================================ document
const char* NodeType(const JVal& n) { return n.str("type", ""); }
const char* NodeId(const JVal& n) { return n.str("id", ""); }
JVal& NodeProps(JVal& n) { return n.member("p", JVal::Obj); }
JVal& NodeChildren(JVal& n) { return n.member("ch", JVal::Arr); }
std::string DisplayName(const JVal& n, bool ru) {
    const TypeDef* td = FindType(NodeType(n)); std::string name = td ? (ru ? td->ru : td->en) : NodeType(n);
    const JVal* p = n.get("p"); if (!p) return name;
    static const char* const keys[] = { "title", "label", "text", "popupId" };
    for (int i = 0; i < 4; i++) { const char* s = p->str(keys[i], ""); if (*s) { std::string t = s; size_t nl = t.find('\n'); if (nl != std::string::npos) t = t.substr(0, nl); if (t.size() > 40) { size_t cut = 40; while (cut > 0 && ((unsigned char)t[cut] & 0xC0) == 0x80) cut--; t = t.substr(0, cut) + "…"; } return t + "  ·  " + name; } }
    return name;
}
bool ValidIdentifier(const std::string& s) {
    if (s.empty() || s.size() > 48 || isdigit((unsigned char)s[0])) return false;
    for (size_t i = 0; i < s.size(); i++) if (!(isalnum((unsigned char)s[i]) || s[i] == '_') || (unsigned char)s[i] >= 0x80) return false;
    static const char* const kw[] = { "if", "else", "for", "while", "do", "int", "float", "double", "bool", "char", "true", "false", "return", "class", "struct", "void", "new", "delete", "this", "switch", "case",
        "break", "continue", "static", "const", "namespace", "using", "auto", "long", "short", "unsigned", "signed", "default", "goto", "enum", "union", "public", "private", "protected", "template", "typename",
        "operator", "sizeof", "nullptr", "try", "catch", "throw", "virtual", "friend", "inline", "extern", "register", "volatile", "and", "or", "not", "end", "function", "local", "nil", "then", "elseif", "repeat", "until", "in", "vars", "state" };
    for (size_t i = 0; i < sizeof(kw) / sizeof(kw[0]); i++) if (s == kw[i]) return false;
    return true;
}
std::string MakeIdentifier(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size() && o.size() < 40; i++) { unsigned char c = (unsigned char)s[i]; if (isalnum(c) && c < 0x80) o.push_back((char)tolower(c)); else if (!o.empty() && o[o.size() - 1] != '_') o.push_back('_'); }
    while (!o.empty() && o[o.size() - 1] == '_') o.erase(o.size() - 1);
    if (o.empty() || isdigit((unsigned char)o[0])) o = "v" + o;
    if (!ValidIdentifier(o)) o += "_v";
    return o;
}
JVal& Document::Nodes() { return root.member("nodes", JVal::Arr); }
JVal& Document::Vars() { return root.member("vars", JVal::Arr); }
JVal& Document::Fonts() { return root.member("fonts", JVal::Arr); }
JVal& Document::Theme() { return root.member("theme", JVal::Obj); }
JVal& Document::Canvas() { return root.member("canvas", JVal::Obj); }
JVal& Document::Code() { return root.member("code", JVal::Obj); }
JVal& Document::Options() { return root.member("options", JVal::Obj); }

static void NormNodes(JVal& arr, int depth, std::set<std::string>& ids, int& counter) {
    if (arr.t != JVal::Arr) { arr = JVal::MakeArr(); return; }
    std::vector<JVal> keep;
    for (size_t i = 0; i < arr.a.size() && keep.size() < 2000; i++) {
        JVal& n = arr.a[i];
        if (n.t != JVal::Obj || !*n.str("type", "") || depth > 40) continue;
        std::string id = n.str("id", "");
        bool bad = id.empty() || id.size() > 32 || ids.count(id);
        for (size_t k = 0; k < id.size() && !bad; k++) if (!(isalnum((unsigned char)id[k]) || id[k] == '_')) bad = true;
        if (bad) { do { char b[24]; snprintf(b, sizeof(b), "n%d", ++counter); id = b; } while (ids.count(id)); n.setStr("id", id); }
        ids.insert(id);
        n.member("p", JVal::Obj);
        NormNodes(n.member("ch", JVal::Arr), depth + 1, ids, counter);
        keep.push_back(n);
    }
    arr.a.swap(keep);
}
void Document::Load(const JVal& r, const std::string& nm) {
    root = r.t == JVal::Obj ? r : JVal::MakeObj(); name = nm;
    root.setStr("format", "imforge/1");
    std::set<std::string> ids; int counter = (int)root.num("nextId", 0);
    NormNodes(Nodes(), 0, ids, counter);
    root.setNum("nextId", counter);
    JVal& vars = Vars(); std::vector<JVal> keep; std::set<std::string> names;
    for (size_t i = 0; i < vars.a.size(); i++) {
        JVal& v = vars.a[i]; if (v.t != JVal::Obj) continue;
        std::string n = v.str("name", ""); if (!ValidIdentifier(n) || names.count(n)) continue;
        const char* ty = v.str("type", "bool");
        if (strcmp(ty, "bool") && strcmp(ty, "int") && strcmp(ty, "float") && strcmp(ty, "string") && strcmp(ty, "color")) v.setStr("type", "bool");
        names.insert(n); keep.push_back(v);
    }
    vars.a.swap(keep);
    JVal& fonts = Fonts(); keep.clear(); std::set<std::string> fids;
    for (size_t i = 0; i < fonts.a.size(); i++) { JVal& f = fonts.a[i]; if (f.t != JVal::Obj) continue; std::string id = f.str("id", ""); if (id.empty() || fids.count(id)) continue; fids.insert(id); keep.push_back(f); }
    fonts.a.swap(keep);
    if (fonts.a.empty()) { JVal f = JVal::MakeObj(); f.setStr("id", "f1"); f.setStr("name", "Roboto"); f.setStr("file", "Roboto-Medium.ttf"); f.setNum("size", 16); f.setBool("cyr", true); fonts.a.push_back(f); }
    if (!fids.count(root.str("defFont", ""))) root.setStr("defFont", fonts.a[0].str("id", "f1"));
    JVal& th = Theme(); if (!*th.str("base", "")) th.setStr("base", "dark");
    th.member("colors", JVal::Obj); th.member("style", JVal::Obj); th.member("anim", JVal::Obj);
    JVal& cv = Canvas(); if (cv.num("w", 0) < 64) cv.setNum("w", 1280); if (cv.num("h", 0) < 64) cv.setNum("h", 720);
    if (!cv.has("bg")) cv.setStr("bg", "#14161cff"); if (!cv.has("bgKind")) cv.setNum("bgKind", 2);
    Code(); JVal& opt = Options(); if (!*opt.str("ns", "")) opt.setStr("ns", "Menu");
    dirty = true; unsaved = false; pending = false; undo.clear(); redo.clear(); checkpoint = Serialize();
}
std::string Document::Serialize(int indent) const { return ImForge::JDump(root, indent); }
void Document::Checkpoint() {
    if (!pending) return;
    pending = false;
    std::string now = Serialize();
    if (now == checkpoint) return;
    undo.push_back(checkpoint); if (undo.size() > 120) undo.erase(undo.begin());
    redo.clear(); checkpoint.swap(now);
}
static bool Restore(Document& d, const std::string& json) {
    JVal r; if (!ImForge::JParse(json.c_str(), json.size(), r, 0)) return false;
    d.root = r; d.checkpoint = json; d.dirty = true; d.unsaved = true; d.pending = false; return true;
}
bool Document::Undo() { Checkpoint(); if (undo.empty()) return false; std::string cur = checkpoint, prev = undo.back(); undo.pop_back(); if (!Restore(*this, prev)) return false; redo.push_back(cur); return true; }
bool Document::Redo() { Checkpoint(); if (redo.empty()) return false; std::string cur = checkpoint, next = redo.back(); redo.pop_back(); if (!Restore(*this, next)) return false; undo.push_back(cur); return true; }

static JVal* FindIn(JVal& arr, const std::string& id) {
    for (size_t i = 0; i < arr.a.size(); i++) { JVal& n = arr.a[i]; if (id == NodeId(n)) return &n; JVal* ch = n.find("ch"); if (ch) { JVal* r = FindIn(*ch, id); if (r) return r; } }
    return 0;
}
JVal* Document::Find(const std::string& id) { return id.empty() ? 0 : FindIn(Nodes(), id); }
static bool LocateIn(JVal& arr, JVal* parentNode, const std::string& id, JVal** outArr, int* index, JVal** parent) {
    for (size_t i = 0; i < arr.a.size(); i++) {
        JVal& n = arr.a[i];
        if (id == NodeId(n)) { *outArr = &arr; *index = (int)i; if (parent) *parent = parentNode; return true; }
        JVal* ch = n.find("ch"); if (ch && LocateIn(*ch, &n, id, outArr, index, parent)) return true;
    }
    return false;
}
bool Document::Locate(const std::string& id, JVal** arr, int* index, JVal** parent) { return !id.empty() && LocateIn(Nodes(), 0, id, arr, index, parent); }
std::string Document::NewId() {
    int counter = (int)root.num("nextId", 0); std::string id;
    do { char b[24]; snprintf(b, sizeof(b), "n%d", ++counter); id = b; } while (Find(id));
    root.setNum("nextId", counter); return id;
}
const JVal* Document::FindVar(const std::string& nm) const {
    const JVal* vars = root.get("vars"); if (!vars) return 0;
    for (size_t i = 0; i < vars->a.size(); i++) if (nm == vars->a[i].str("name", "")) return &vars->a[i];
    return 0;
}
std::vector<std::string> Document::VarNames(const char* type) const {
    std::vector<std::string> out; const JVal* vars = root.get("vars"); if (!vars) return out;
    for (size_t i = 0; i < vars->a.size(); i++) if (!type || !*type || !strcmp(type, vars->a[i].str("type", ""))) out.push_back(vars->a[i].str("name", ""));
    return out;
}
std::string Document::AddVar(const char* type, const std::string& base) {
    std::string b = MakeIdentifier(base.empty() ? type : base), nm = b;
    for (int i = 2; FindVar(nm); i++) { char s[16]; snprintf(s, sizeof(s), "%d", i); nm = b + s; }
    JVal v = JVal::MakeObj(); v.setStr("name", nm); v.setStr("type", type);
    if (!strcmp(type, "bool")) v.setBool("val", false); else if (!strcmp(type, "int")) v.setNum("val", 0); else if (!strcmp(type, "float")) v.setNum("val", 0.5);
    else if (!strcmp(type, "string")) v.setStr("val", ""); else v.setStr("val", "#5b8cffff");
    Vars().a.push_back(v); Touch(); return nm;
}
static void ReplaceWord(std::string& s, const std::string& from, const std::string& to) {
    for (size_t pos = 0; (pos = s.find(from, pos)) != std::string::npos;) {
        bool l = pos == 0 || !(isalnum((unsigned char)s[pos - 1]) || s[pos - 1] == '_'), r = pos + from.size() >= s.size() || !(isalnum((unsigned char)s[pos + from.size()]) || s[pos + from.size()] == '_');
        if (l && r) { s.replace(pos, from.size(), to); pos += to.size(); } else pos += from.size();
    }
}
static void RenameIn(JVal& arr, const std::string& from, const std::string& to) {
    for (size_t i = 0; i < arr.a.size(); i++) {
        JVal& p = NodeProps(arr.a[i]);
        for (size_t k = 0; k < p.o.size(); k++) {
            JVal& v = p.o[k].second; const std::string& key = p.o[k].first; if (v.t != JVal::Str) continue;
            if (key == "var" || key == "openVar" || key == "actToggle" || key == "actSetVar") { if (v.s == from) v.s = to; }
            else if (key == "cond" || key == "disabledCond") ReplaceWord(v.s, from, to);
            else if (key.find("Lua") == std::string::npos && key.find("Cpp") == std::string::npos && key != "lua" && key != "cpp") {
                for (size_t pos = 0; (pos = v.s.find("{" + from, pos)) != std::string::npos;) { size_t e = pos + 1 + from.size(); if (e < v.s.size() && (v.s[e] == '}' || v.s[e] == ':')) v.s.replace(pos + 1, from.size(), to); pos = e; }
            }
        }
        RenameIn(NodeChildren(arr.a[i]), from, to);
    }
}
bool Document::RenameVar(const std::string& from, const std::string& to) {
    if (from == to) return true;
    if (!ValidIdentifier(to) || FindVar(to)) return false;
    JVal& vars = Vars(); bool found = false;
    for (size_t i = 0; i < vars.a.size(); i++) if (from == vars.a[i].str("name", "")) { vars.a[i].setStr("name", to); found = true; }
    if (!found) return false;
    RenameIn(Nodes(), from, to); Touch(); return true;
}
void Document::RemoveVar(const std::string& nm) {
    JVal& vars = Vars();
    for (size_t i = 0; i < vars.a.size(); i++) if (nm == vars.a[i].str("name", "")) { vars.a.erase(vars.a.begin() + (long)i); Touch(); return; }
}
std::string Document::AddFont(const std::string& file, float size) {
    JVal& fonts = Fonts(); std::string id; int k = (int)fonts.a.size();
    for (;;) { char b[16]; snprintf(b, sizeof(b), "f%d", ++k); id = b; bool used = false; for (size_t i = 0; i < fonts.a.size(); i++) if (id == fonts.a[i].str("id", "")) used = true; if (!used) break; }
    std::string nm = file; size_t dot = nm.find_last_of('.'); if (dot != std::string::npos) nm = nm.substr(0, dot);
    JVal f = JVal::MakeObj(); f.setStr("id", id); f.setStr("name", nm); f.setStr("file", file); f.setNum("size", size); f.setBool("cyr", true);
    fonts.a.push_back(f); Touch(); return id;
}

static void Reassign(Document& d, JVal& n, std::set<std::string>& used) {
    std::string id; int counter = (int)d.root.num("nextId", 0);
    do { char b[24]; snprintf(b, sizeof(b), "n%d", ++counter); id = b; } while (d.Find(id) || used.count(id));
    d.root.setNum("nextId", counter); used.insert(id); n.setStr("id", id);
    JVal& ch = NodeChildren(n); for (size_t i = 0; i < ch.a.size(); i++) Reassign(d, ch.a[i], used);
}
static const char* VarTypeFor(const JVal& n) { const TypeDef* td = FindType(NodeType(n)); return td ? td->varType : ""; }
// Declares the variables a pasted subtree refers to. unique: give every name a fresh variable (snippets).
static void BindVars(Document& d, JVal& n, bool unique, std::map<std::string, std::string>& renamed) {
    const char* vt = VarTypeFor(n); JVal& p = NodeProps(n);
    if (*vt) {
        std::string cur = p.str("var", "");
        if (cur.empty()) p.setStr("var", d.AddVar(vt, MakeIdentifier(NodeType(n))));
        else if (renamed.count(cur)) p.setStr("var", renamed[cur]);
        else if (unique || !d.FindVar(cur)) { std::string nn = d.AddVar(vt, cur); renamed[cur] = nn; p.setStr("var", nn); }
    }
    JVal& ch = NodeChildren(n); for (size_t i = 0; i < ch.a.size(); i++) BindVars(d, ch.a[i], unique, renamed);
}
static bool SubtreeOk(const JVal& n, const char* parentType, int depth) {
    if (depth > 40 || !CanContain(parentType, NodeType(n))) return false;
    const JVal* ch = n.get("ch"); if (ch) for (size_t i = 0; i < ch->a.size(); i++) if (!SubtreeOk(ch->a[i], NodeType(n), depth + 1)) return false;
    return true;
}
// Puts a node into the tree relative to the selection: inside it when possible, otherwise after it (walking up).
static bool Place(Document& d, const JVal& node, std::string sel, bool sibling, std::string* err) {
    const char* type = NodeType(node);
    if (!strcmp(type, "Window")) { d.Nodes().a.push_back(node); return true; }
    JVal* s = d.Find(sel);
    if (!s) {
        JVal& nodes = d.Nodes();
        for (size_t i = 0; i < nodes.a.size() && !s; i++) if (!strcmp(NodeType(nodes.a[i]), "Window")) s = &nodes.a[i];
        if (!s) { if (err) *err = "Add a window first"; return false; }
        sel = NodeId(*s); sibling = false;
    }
    if (!sibling && CanContain(NodeType(*s), type)) { NodeChildren(*s).a.push_back(node); return true; }
    std::string cur = sel;
    for (int guard = 0; guard < 64; guard++) {
        JVal* arr; int idx; JVal* parent;
        if (!d.Locate(cur, &arr, &idx, &parent)) break;
        if (CanContain(parent ? NodeType(*parent) : 0, type)) { arr->a.insert(arr->a.begin() + idx + 1, node); return true; }
        if (!parent) break;
        cur = NodeId(*parent);
    }
    if (err) {
        if (!strcmp(type, "TabItem")) *err = "Select a tab bar first"; else if (!strcmp(type, "Page")) *err = "Select a sidebar first";
        else if (!strcmp(type, "Menu")) *err = "Select a menu bar first"; else if (!strcmp(type, "MenuItem")) *err = "Select a menu or popup first";
        else if (!strcmp(type, "MenuBar")) *err = "Select a window first"; else *err = "Cannot be placed here";
    }
    return false;
}
static JVal MakeChild(Document& d, const char* type, const char* propsJson) {
    JVal n = JVal::MakeObj(); n.setStr("id", d.NewId()); n.setStr("type", type);
    JVal p; if (!ImForge::JParse(propsJson, strlen(propsJson), p, 0) || p.t != JVal::Obj) p = JVal::MakeObj();
    n.set("p", p); n.set("ch", JVal::MakeArr()); return n;
}
std::string Document::Add(const char* type, const std::string& sel, std::string* err) {
    const TypeDef* td = FindType(type); if (!td) { if (err) *err = "Unknown widget type"; return ""; }
    JVal n = MakeChild(*this, type, td->defaults);
    std::string id = NodeId(n);
    JVal& ch = NodeChildren(n);
    if (!strcmp(type, "TabBar")) for (int i = 1; i <= 2; i++) { JVal t = MakeChild(*this, "TabItem", i == 1 ? "{\"label\":\"Tab 1\"}" : "{\"label\":\"Tab 2\"}"); NodeChildren(t).a.push_back(MakeChild(*this, "Text", i == 1 ? "{\"text\":\"Tab 1 content\"}" : "{\"text\":\"Tab 2 content\"}")); ch.a.push_back(t); }
    if (!strcmp(type, "NavTabs")) for (int i = 1; i <= 3; i++) { char b[64]; snprintf(b, sizeof(b), "{\"label\":\"Page %d\"}", i); JVal t = MakeChild(*this, "Page", b); snprintf(b, sizeof(b), "{\"text\":\"Page %d content\"}", i); NodeChildren(t).a.push_back(MakeChild(*this, "Text", b)); ch.a.push_back(t); }
    if (!strcmp(type, "MenuBar")) { JVal m = MakeChild(*this, "Menu", "{\"label\":\"File\"}"); NodeChildren(m).a.push_back(MakeChild(*this, "MenuItem", "{\"label\":\"Open\"}")); NodeChildren(m).a.push_back(MakeChild(*this, "MenuItem", "{\"label\":\"Save\"}")); ch.a.push_back(m); }
    if (!strcmp(type, "Table")) for (int i = 1; i <= 4; i++) { char b[48]; snprintf(b, sizeof(b), "{\"text\":\"Cell %d\"}", i); ch.a.push_back(MakeChild(*this, "Text", b)); }
    if (!strcmp(type, "Popup")) ch.a.push_back(MakeChild(*this, "Text", "{\"text\":\"Popup content\"}"));
    if (!strcmp(type, "Window") || !strcmp(type, "Child") || !strcmp(type, "Header") || !strcmp(type, "Tree")) ch.a.push_back(MakeChild(*this, "Text", "{\"text\":\"Text\"}"));
    if (*td->varType) NodeProps(n).setStr("var", AddVar(td->varType, MakeIdentifier(td->type)));
    if (!strcmp(type, "Window")) { int count = (int)Nodes().a.size(); JVal& p = NodeProps(n); p.setNum("x", 80 + count * 30); p.setNum("y", 80 + count * 30); }
    if (!Place(*this, n, sel, false, err)) return "";
    Touch(); return id;
}
std::string Document::InsertJson(const std::string& json, const std::string& sel, std::string* err) {
    JVal arr; std::string perr;
    bool unique = !json.empty() && json[0] == '!';       // snippets start with '!': every variable gets a fresh name
    const char* text = json.c_str() + (unique ? 1 : 0);
    if (!ImForge::JParse(text, strlen(text), arr, &perr)) { if (err) *err = "Clipboard does not hold widgets"; return ""; }
    if (arr.t == JVal::Obj) { JVal a = JVal::MakeArr(); a.a.push_back(arr); arr = a; }
    if (arr.t != JVal::Arr || arr.a.empty()) { if (err) *err = "Clipboard does not hold widgets"; return ""; }
    std::string last, cur = sel; bool sibling = false; std::set<std::string> used; std::map<std::string, std::string> renamed;
    JVal backup = root;
    for (size_t i = 0; i < arr.a.size(); i++) {
        JVal n = arr.a[i];
        if (n.t != JVal::Obj || !FindType(NodeType(n))) continue;
        n.member("p", JVal::Obj); n.member("ch", JVal::Arr);
        Reassign(*this, n, used);
        JVal* s = Find(cur); const char* parentType = 0;
        if (!strcmp(NodeType(n), "Window")) parentType = 0;
        else if (s && !sibling && CanContain(NodeType(*s), NodeType(n))) parentType = NodeType(*s);
        else parentType = "Group";
        if (!SubtreeOk(n, parentType, 0)) { root = backup; if (err) *err = "These widgets cannot be nested like this"; return ""; }
        BindVars(*this, n, unique, renamed);
        if (!Place(*this, n, cur, sibling, err)) { root = backup; return ""; }
        last = NodeId(n); cur = last; sibling = true;
    }
    if (last.empty()) { if (err) *err = "Nothing to paste"; return ""; }
    Touch(); return last;
}
std::string Document::CopyJson(const std::string& id) { JVal* n = Find(id); if (!n) return ""; JVal arr = JVal::MakeArr(); arr.a.push_back(*n); return ImForge::JDump(arr); }
std::string Document::Remove(const std::string& id) {
    JVal* arr; int idx; JVal* parent; if (!Locate(id, &arr, &idx, &parent)) return "";
    std::string next;
    if (idx + 1 < (int)arr->a.size()) next = NodeId(arr->a[(size_t)idx + 1]); else if (idx > 0) next = NodeId(arr->a[(size_t)idx - 1]); else if (parent) next = NodeId(*parent);
    arr->a.erase(arr->a.begin() + idx); Touch(); return next;
}
std::string Document::Duplicate(const std::string& id, std::string* err) {
    JVal* arr; int idx; JVal* parent; if (!Locate(id, &arr, &idx, &parent)) return "";
    JVal n = arr->a[(size_t)idx]; std::set<std::string> used; Reassign(*this, n, used);
    if (!strcmp(NodeType(n), "Window")) { JVal& p = NodeProps(n); p.setNum("x", p.num("x", 60) + 30); p.setNum("y", p.num("y", 60) + 30); }
    if (!Locate(id, &arr, &idx, &parent)) return "";
    std::string nid = NodeId(n); arr->a.insert(arr->a.begin() + idx + 1, n); Touch(); (void)err; return nid;
}
bool Document::Move(const std::string& id, int dir) {
    JVal* arr; int idx; JVal* parent; if (!Locate(id, &arr, &idx, &parent)) return false;
    int to = idx + dir; if (to < 0 || to >= (int)arr->a.size()) return false;
    std::swap(arr->a[(size_t)idx], arr->a[(size_t)to]); Touch(); return true;
}
bool Document::Indent(const std::string& id) {
    JVal* arr; int idx; JVal* parent; if (!Locate(id, &arr, &idx, &parent) || idx == 0) return false;
    JVal& prev = arr->a[(size_t)idx - 1];
    if (!CanContain(NodeType(prev), NodeType(arr->a[(size_t)idx]))) return false;
    JVal n = arr->a[(size_t)idx]; arr->a.erase(arr->a.begin() + idx);
    NodeChildren(arr->a[(size_t)idx - 1]).a.push_back(n); Touch(); return true;
}
bool Document::Outdent(const std::string& id) {
    JVal* arr; int idx; JVal* parent; if (!Locate(id, &arr, &idx, &parent) || !parent) return false;
    std::string pid = NodeId(*parent); JVal* parr; int pidx; JVal* grand;
    if (!Locate(pid, &parr, &pidx, &grand)) return false;
    if (!CanContain(grand ? NodeType(*grand) : 0, NodeType(arr->a[(size_t)idx]))) return false;
    JVal n = arr->a[(size_t)idx]; arr->a.erase(arr->a.begin() + idx);
    if (!Locate(pid, &parr, &pidx, &grand)) return false;
    parr->a.insert(parr->a.begin() + pidx + 1, n); Touch(); return true;
}

// ============================================================ colours and themes
std::string HexColor(float r, float g, float b, float a) {
    int c[4] = { (int)(r * 255.0f + 0.5f), (int)(g * 255.0f + 0.5f), (int)(b * 255.0f + 0.5f), (int)(a * 255.0f + 0.5f) };
    for (int i = 0; i < 4; i++) c[i] = c[i] < 0 ? 0 : (c[i] > 255 ? 255 : c[i]);
    char buf[16]; snprintf(buf, sizeof(buf), "#%02x%02x%02x%02x", c[0], c[1], c[2], c[3]); return buf;
}
bool ParseHexColor(const char* s, float out[4]) {
    if (!s) return false; if (*s == '#') s++;
    size_t n = strlen(s); if (n != 6 && n != 8 && n != 3) return false;
    for (size_t i = 0; i < n; i++) if (!isxdigit((unsigned char)s[i])) return false;
    unsigned long v = strtoul(s, 0, 16);
    if (n == 3) { out[0] = (float)((v >> 8) & 15) / 15.0f; out[1] = (float)((v >> 4) & 15) / 15.0f; out[2] = (float)(v & 15) / 15.0f; out[3] = 1.0f; }
    else if (n == 6) { out[0] = (float)((v >> 16) & 255) / 255.0f; out[1] = (float)((v >> 8) & 255) / 255.0f; out[2] = (float)(v & 255) / 255.0f; out[3] = 1.0f; }
    else { out[0] = (float)((v >> 24) & 255) / 255.0f; out[1] = (float)((v >> 16) & 255) / 255.0f; out[2] = (float)((v >> 8) & 255) / 255.0f; out[3] = (float)(v & 255) / 255.0f; }
    return true;
}
struct C4 { float r, g, b, a; };
static C4 FromU(unsigned v) { C4 c = { (float)((v >> 24) & 255) / 255.0f, (float)((v >> 16) & 255) / 255.0f, (float)((v >> 8) & 255) / 255.0f, (float)(v & 255) / 255.0f }; return c; }
static C4 Mix(C4 a, C4 b, float t) { C4 c = { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t }; return c; }
static C4 Alpha(C4 c, float a) { c.a = a; return c; }
static void SetC(JVal& cols, const char* name, C4 c) { cols.setStr(name, HexColor(c.r, c.g, c.b, c.a)); }
static void SetV2(JVal& st, const char* name, double x, double y) { JVal a = JVal::MakeArr(); a.a.push_back(JVal::MakeNum(x)); a.a.push_back(JVal::MakeNum(y)); st.set(name, a); }
void GenerateTheme(JVal& theme, unsigned ubg, unsigned usurf, unsigned uacc, unsigned uacc2, unsigned utext, float rounding, bool border) {
    C4 bg = FromU(ubg), surf = FromU(usurf), acc = FromU(uacc), acc2 = FromU(uacc2), text = FromU(utext);
    bool light = (bg.r * 0.3f + bg.g * 0.59f + bg.b * 0.11f) > 0.55f;
    C4 black = { 0, 0, 0, 1 }, none = { 0, 0, 0, 0 };
    JVal anim; const JVal* oldAnim = theme.get("anim"); if (oldAnim) anim = *oldAnim; else anim = JVal::MakeObj();
    theme = JVal::MakeObj(); theme.setStr("base", light ? "light" : "dark"); theme.set("anim", anim);
    JVal cols = JVal::MakeObj();
    C4 line = Alpha(Mix(surf, text, 0.22f), 0.7f);
    SetC(cols, "Text", text); SetC(cols, "TextDisabled", Mix(text, bg, 0.5f));
    SetC(cols, "WindowBg", Alpha(bg, 0.98f)); SetC(cols, "ChildBg", Alpha(Mix(bg, surf, 0.55f), 0.6f)); SetC(cols, "PopupBg", Alpha(Mix(bg, surf, 0.5f), 0.98f));
    SetC(cols, "Border", line); SetC(cols, "BorderShadow", none);
    SetC(cols, "FrameBg", surf); SetC(cols, "FrameBgHovered", Mix(surf, acc, 0.2f)); SetC(cols, "FrameBgActive", Mix(surf, acc, 0.38f));
    SetC(cols, "TitleBg", Mix(bg, light ? text : black, 0.12f)); SetC(cols, "TitleBgActive", Mix(bg, acc, 0.22f)); SetC(cols, "TitleBgCollapsed", Alpha(Mix(bg, black, 0.12f), 0.8f));
    SetC(cols, "MenuBarBg", Mix(bg, surf, 0.6f)); SetC(cols, "ScrollbarBg", none);
    SetC(cols, "ScrollbarGrab", Mix(surf, text, 0.2f)); SetC(cols, "ScrollbarGrabHovered", Mix(surf, text, 0.35f)); SetC(cols, "ScrollbarGrabActive", acc);
    SetC(cols, "CheckMark", acc); SetC(cols, "SliderGrab", acc); SetC(cols, "SliderGrabActive", acc2);
    SetC(cols, "Button", Mix(surf, acc, 0.28f)); SetC(cols, "ButtonHovered", Mix(surf, acc, 0.55f)); SetC(cols, "ButtonActive", acc);
    SetC(cols, "Header", Mix(surf, acc, 0.3f)); SetC(cols, "HeaderHovered", Mix(surf, acc, 0.48f)); SetC(cols, "HeaderActive", Mix(surf, acc, 0.7f));
    SetC(cols, "Separator", line); SetC(cols, "SeparatorHovered", Mix(line, acc, 0.6f)); SetC(cols, "SeparatorActive", acc);
    SetC(cols, "ResizeGrip", Alpha(acc, 0.25f)); SetC(cols, "ResizeGripHovered", Alpha(acc, 0.6f)); SetC(cols, "ResizeGripActive", Alpha(acc, 0.9f));
    SetC(cols, "Tab", Mix(bg, surf, 0.85f)); SetC(cols, "TabHovered", Mix(surf, acc, 0.55f)); SetC(cols, "TabSelected", Mix(surf, acc, 0.4f));
    SetC(cols, "TabDimmed", Mix(bg, surf, 0.5f)); SetC(cols, "TabDimmedSelected", Mix(surf, acc, 0.22f));
    SetC(cols, "PlotLines", acc); SetC(cols, "PlotLinesHovered", acc2); SetC(cols, "PlotHistogram", acc); SetC(cols, "PlotHistogramHovered", acc2);
    SetC(cols, "TableHeaderBg", Mix(bg, surf, 0.9f)); SetC(cols, "TableBorderStrong", line); SetC(cols, "TableBorderLight", Alpha(line, 0.35f));
    SetC(cols, "TableRowBg", none); SetC(cols, "TableRowBgAlt", Alpha(text, 0.04f));
    SetC(cols, "TextSelectedBg", Alpha(acc, 0.35f)); SetC(cols, "DragDropTarget", acc2); SetC(cols, "NavCursor", acc);
    SetC(cols, "NavWindowingHighlight", Alpha(text, 0.7f)); SetC(cols, "NavWindowingDimBg", Alpha(black, 0.3f)); SetC(cols, "ModalWindowDimBg", Alpha(black, 0.5f));
    theme.set("colors", cols);
    JVal st = JVal::MakeObj();
    st.setNum("WindowRounding", rounding * 1.4f); st.setNum("ChildRounding", rounding); st.setNum("FrameRounding", rounding); st.setNum("PopupRounding", rounding);
    st.setNum("GrabRounding", rounding); st.setNum("TabRounding", rounding); st.setNum("ScrollbarRounding", rounding > 9 ? 9 : rounding);
    st.setNum("WindowBorderSize", border ? 1 : 0); st.setNum("ChildBorderSize", border ? 1 : 0); st.setNum("FrameBorderSize", 0); st.setNum("PopupBorderSize", 1);
    SetV2(st, "WindowPadding", 14, 14); SetV2(st, "FramePadding", 10, 7); SetV2(st, "ItemSpacing", 9, 8); SetV2(st, "ItemInnerSpacing", 7, 6);
    st.setNum("ScrollbarSize", 10); st.setNum("GrabMinSize", 14); SetV2(st, "WindowTitleAlign", 0.5, 0.5);
    theme.set("style", st);
}
struct Preset { const char* name; unsigned bg, surf, acc, acc2, text; float rounding; bool border; const char* base; };
static const Preset kPresets[] = {
    { "Midnight", 0x12141cff, 0x222739ff, 0x5b8cffff, 0xb45cffff, 0xe8ebf5ff, 8, false, 0 },
    { "Neon Violet", 0x120f1cff, 0x231c36ff, 0xa855f7ff, 0xec4899ff, 0xf1eaffff, 10, false, 0 },
    { "Crimson", 0x151012ff, 0x2a1b20ff, 0xef4444ff, 0xf97316ff, 0xf5e9ebff, 6, false, 0 },
    { "Emerald", 0x0e1513ff, 0x1a2924ff, 0x10b981ff, 0x34d399ff, 0xe6f4efff, 8, false, 0 },
    { "Amber", 0x16130dff, 0x2a2418ff, 0xf59e0bff, 0xfbbf24ff, 0xf7f0e1ff, 6, false, 0 },
    { "Cyber Cyan", 0x0b1418ff, 0x13262eff, 0x22d3eeff, 0x3b82f6ff, 0xe3f6fbff, 3, true, 0 },
    { "AMOLED", 0x000000ff, 0x16161aff, 0x3b82f6ff, 0x60a5faff, 0xf2f2f2ff, 10, true, 0 },
    { "Blurple", 0x1e1f22ff, 0x2b2d31ff, 0x5865f2ff, 0x8891f7ff, 0xf2f3f5ff, 8, false, 0 },
    { "Graphite", 0x1b1b1dff, 0x2c2c30ff, 0x9ca3afff, 0xd1d5dbff, 0xededefff, 3, true, 0 },
    { "Paper", 0xf5f6f8ff, 0xe1e5ecff, 0x2563ebff, 0x7c3aedff, 0x1b1f29ff, 8, true, 0 },
    { "Sakura", 0xfff5f8ff, 0xfbdde6ff, 0xec4899ff, 0xf472b6ff, 0x3b1d2aff, 12, true, 0 },
    { "ImGui Dark", 0x0f0f0fff, 0x294a7aff, 0x4296faff, 0x4296faff, 0xffffffff, 0, true, "dark" },
    { "ImGui Light", 0xf0f0f0ff, 0xffffffff, 0x4296faff, 0x4296faff, 0x000000ff, 0, true, "light" },
    { "ImGui Classic", 0x000000ff, 0x6e6e6eff, 0x6666e6ff, 0x6666e6ff, 0xe6e6e6ff, 0, true, "classic" },
};
int ThemeCount() { return COUNT(kPresets); }
const char* ThemeName(int i) { return kPresets[i].name; }
unsigned ThemeSwatch(int i, int which) { const Preset& p = kPresets[i]; return which == 0 ? p.bg : which == 1 ? p.surf : which == 2 ? p.acc : p.text; }
void ApplyThemePreset(JVal& theme, int i) {
    if (i < 0 || i >= COUNT(kPresets)) return;
    const Preset& p = kPresets[i];
    if (p.base) { JVal anim; const JVal* a = theme.get("anim"); anim = a ? *a : JVal::MakeObj(); theme = JVal::MakeObj(); theme.setStr("base", p.base); theme.set("colors", JVal::MakeObj()); theme.set("style", JVal::MakeObj()); theme.set("anim", anim); return; }
    GenerateTheme(theme, p.bg, p.surf, p.acc, p.acc2, p.text, p.rounding, p.border);
}

// ============================================================ templates and snippets
// "@English|Русский@" inside the JSON below is replaced by one of the two texts.
static std::string Localize(const char* s, bool ru) {
    std::string out;
    for (const char* p = s; *p;) {
        if (*p == '@') { const char* bar = strchr(p + 1, '|'); const char* end = bar ? strchr(bar + 1, '@') : 0;
            if (bar && end) { if (ru) out.append(bar + 1, (size_t)(end - bar - 1)); else out.append(p + 1, (size_t)(bar - p - 1)); p = end + 1; continue; } }
        out.push_back(*p++);
    }
    return out;
}
#define HEAD(name) "{\"format\":\"imforge/1\",\"name\":\"" name "\",\"canvas\":{\"w\":1280,\"h\":720,\"bg\":\"#14161cff\",\"bgKind\":2}," \
    "\"fonts\":[{\"id\":\"f1\",\"name\":\"Roboto\",\"file\":\"Roboto-Medium.ttf\",\"size\":17,\"cyr\":true},{\"id\":\"f2\",\"name\":\"Roboto Big\",\"file\":\"Roboto-Medium.ttf\",\"size\":24,\"cyr\":true}],\"defFont\":\"f1\","
#define ANIM_ON "\"anim\":{\"on\":true,\"smooth\":true,\"hoverDur\":0.16,\"ease\":\"outCubic\",\"hoverScale\":1,\"pressScale\":0.97}"
static const char* const kTemplates[] = {
// 0: empty
HEAD("Menu") "\"vars\":[],\"nodes\":[{\"id\":\"w1\",\"type\":\"Window\",\"p\":{\"title\":\"@Menu|Меню@\",\"x\":120,\"y\":90,\"w\":420,\"h\":320},\"ch\":["
"{\"id\":\"t1\",\"type\":\"Text\",\"p\":{\"text\":\"@Add widgets from the + tab|Добавляйте виджеты на вкладке +@\",\"kind\":1}}]}]}",
// 1: sidebar mod menu
HEAD("Sidebar menu") "\"vars\":[{\"name\":\"menu_open\",\"type\":\"bool\",\"val\":true},{\"name\":\"tab\",\"type\":\"int\",\"val\":0},{\"name\":\"aim_enabled\",\"type\":\"bool\",\"val\":true},"
"{\"name\":\"aim_fov\",\"type\":\"float\",\"val\":90},{\"name\":\"aim_smooth\",\"type\":\"int\",\"val\":4},{\"name\":\"aim_bone\",\"type\":\"int\",\"val\":0},{\"name\":\"esp_box\",\"type\":\"bool\",\"val\":true},"
"{\"name\":\"esp_lines\",\"type\":\"bool\",\"val\":false},{\"name\":\"esp_names\",\"type\":\"bool\",\"val\":true},{\"name\":\"esp_color\",\"type\":\"color\",\"val\":\"#5b8cffff\"},{\"name\":\"esp_dist\",\"type\":\"float\",\"val\":250},"
"{\"name\":\"speed\",\"type\":\"float\",\"val\":1},{\"name\":\"god_mode\",\"type\":\"bool\",\"val\":false},{\"name\":\"config\",\"type\":\"int\",\"val\":0},{\"name\":\"nick\",\"type\":\"string\",\"val\":\"\"}],"
"\"theme\":{\"base\":\"dark\",\"colors\":{},\"style\":{}," ANIM_ON "},"
"\"nodes\":[{\"id\":\"w1\",\"type\":\"Window\",\"p\":{\"title\":\"ImForge Menu\",\"x\":250,\"y\":110,\"w\":660,\"h\":450,\"noCollapse\":true,\"openVar\":\"menu_open\",\"wfxOpen\":2,\"wfxShadow\":true,\"wfxBorder\":true,\"wfxTopLine\":true},\"ch\":["
"{\"id\":\"nav\",\"type\":\"NavTabs\",\"p\":{\"var\":\"tab\",\"vertical\":true,\"navSize\":160,\"pageAnim\":3,\"pageAnimDur\":0.28},\"ch\":["
"{\"id\":\"pg1\",\"type\":\"Page\",\"p\":{\"label\":\"@Aimbot|Аимбот@\"},\"ch\":["
"{\"id\":\"a0\",\"type\":\"Text\",\"p\":{\"text\":\"@Aim assist|Помощь в прицеливании@\",\"tfx\":1,\"tfxA\":\"#5b8cffff\",\"tfxB\":\"#d05cffff\",\"font\":\"f2\"}},"
"{\"id\":\"a1\",\"type\":\"Toggle\",\"p\":{\"label\":\"@Enable aimbot|Включить аимбот@\",\"var\":\"aim_enabled\"}},"
"{\"id\":\"a2\",\"type\":\"SliderFloat\",\"p\":{\"label\":\"FOV\",\"var\":\"aim_fov\",\"min\":0,\"max\":180,\"variant\":1,\"w\":-1,\"fmt\":\"%.0f\",\"disabledCond\":\"!aim_enabled\"}},"
"{\"id\":\"a3\",\"type\":\"SliderInt\",\"p\":{\"label\":\"@Smoothing|Сглаживание@\",\"var\":\"aim_smooth\",\"min\":1,\"max\":10,\"variant\":1,\"w\":-1,\"disabledCond\":\"!aim_enabled\"}},"
"{\"id\":\"a4\",\"type\":\"Text\",\"p\":{\"text\":\"@Target bone|Целевая кость@\",\"kind\":2}},"
"{\"id\":\"a5\",\"type\":\"Segmented\",\"p\":{\"var\":\"aim_bone\",\"items\":[\"@Head|Голова@\",\"@Neck|Шея@\",\"@Body|Тело@\"],\"w\":-1}}]},"
"{\"id\":\"pg2\",\"type\":\"Page\",\"p\":{\"label\":\"@Visuals|Визуалы@\"},\"ch\":["
"{\"id\":\"v0\",\"type\":\"Text\",\"p\":{\"text\":\"ESP\",\"tfx\":1,\"tfxA\":\"#5b8cffff\",\"tfxB\":\"#d05cffff\",\"font\":\"f2\"}},"
"{\"id\":\"v1\",\"type\":\"Checkbox\",\"p\":{\"label\":\"@Boxes|Боксы@\",\"var\":\"esp_box\",\"variant\":1}},"
"{\"id\":\"v2\",\"type\":\"Checkbox\",\"p\":{\"label\":\"@Lines|Линии@\",\"var\":\"esp_lines\",\"variant\":1}},"
"{\"id\":\"v3\",\"type\":\"Checkbox\",\"p\":{\"label\":\"@Names|Имена@\",\"var\":\"esp_names\",\"variant\":1}},"
"{\"id\":\"v4\",\"type\":\"ColorEdit\",\"p\":{\"label\":\"@ESP colour|Цвет ESP@\",\"var\":\"esp_color\",\"noInputs\":true}},"
"{\"id\":\"v5\",\"type\":\"SliderFloat\",\"p\":{\"label\":\"@Distance|Дистанция@\",\"var\":\"esp_dist\",\"min\":0,\"max\":500,\"variant\":1,\"w\":-1,\"fmt\":\"%.0f m\"}}]},"
"{\"id\":\"pg3\",\"type\":\"Page\",\"p\":{\"label\":\"@Misc|Разное@\"},\"ch\":["
"{\"id\":\"m1\",\"type\":\"Toggle\",\"p\":{\"label\":\"@God mode|Режим бога@\",\"var\":\"god_mode\"}},"
"{\"id\":\"m2\",\"type\":\"SliderFloat\",\"p\":{\"label\":\"@Speed|Скорость@\",\"var\":\"speed\",\"min\":0.5,\"max\":5,\"w\":-1,\"variant\":1,\"fmt\":\"x%.1f\"}},"
"{\"id\":\"m3\",\"type\":\"Progress\",\"p\":{\"variant\":1,\"value\":0.72,\"stripes\":true,\"h\":10,\"colA\":\"#5b8cffff\",\"colB\":\"#d05cffff\"}}]},"
"{\"id\":\"pg4\",\"type\":\"Page\",\"p\":{\"label\":\"@Config|Конфиг@\"},\"ch\":["
"{\"id\":\"c1\",\"type\":\"InputText\",\"p\":{\"label\":\"@Name|Имя@\",\"var\":\"nick\",\"hint\":\"@config name|имя конфига@\",\"w\":220}},"
"{\"id\":\"c2\",\"type\":\"Combo\",\"p\":{\"label\":\"@Slot|Слот@\",\"var\":\"config\",\"items\":[\"Legit\",\"Rage\",\"Custom\"],\"w\":220}},"
"{\"id\":\"c3\",\"type\":\"Row\",\"p\":{},\"ch\":["
"{\"id\":\"c4\",\"type\":\"Button\",\"p\":{\"label\":\"@Save|Сохранить@\",\"variant\":2,\"colA\":\"#5b8cffff\",\"colB\":\"#d05cffff\",\"w\":140,\"h\":36,\"actNotify\":\"@Config saved|Конфиг сохранён@\",\"actNotifyKind\":1,\"fxOn\":true,\"fxGlow\":true,\"fxGlowHover\":true,\"fxPressScale\":0.95}},"
"{\"id\":\"c5\",\"type\":\"Button\",\"p\":{\"label\":\"@Reset|Сброс@\",\"variant\":3,\"w\":110,\"h\":36,\"actNotify\":\"@Settings reset|Настройки сброшены@\",\"actNotifyKind\":2}}]}]}]}]}]}",
// 2: classic tabs
HEAD("Tabs menu") "\"vars\":[{\"name\":\"enabled\",\"type\":\"bool\",\"val\":true},{\"name\":\"amount\",\"type\":\"float\",\"val\":0.5},{\"name\":\"mode\",\"type\":\"int\",\"val\":0},{\"name\":\"color\",\"type\":\"color\",\"val\":\"#ff8844ff\"},{\"name\":\"count\",\"type\":\"int\",\"val\":3}],"
"\"nodes\":[{\"id\":\"w1\",\"type\":\"Window\",\"p\":{\"title\":\"@Mod menu|Мод-меню@\",\"x\":360,\"y\":120,\"w\":460,\"h\":400},\"ch\":["
"{\"id\":\"tb\",\"type\":\"TabBar\",\"p\":{},\"ch\":["
"{\"id\":\"ta\",\"type\":\"TabItem\",\"p\":{\"label\":\"@Main|Главная@\"},\"ch\":["
"{\"id\":\"x1\",\"type\":\"Checkbox\",\"p\":{\"label\":\"@Enabled|Включено@\",\"var\":\"enabled\"}},"
"{\"id\":\"x2\",\"type\":\"SliderFloat\",\"p\":{\"label\":\"@Amount|Сила@\",\"var\":\"amount\",\"min\":0,\"max\":1}},"
"{\"id\":\"x3\",\"type\":\"Combo\",\"p\":{\"label\":\"@Mode|Режим@\",\"var\":\"mode\",\"items\":[\"@Soft|Мягкий@\",\"@Normal|Обычный@\",\"@Hard|Жёсткий@\"]}},"
"{\"id\":\"x4\",\"type\":\"Separator\",\"p\":{\"text\":\"@Actions|Действия@\"}},"
"{\"id\":\"x5\",\"type\":\"Button\",\"p\":{\"label\":\"@Apply|Применить@\",\"actNotify\":\"@Applied: {amount:%.2f}|Применено: {amount:%.2f}@\",\"actNotifyKind\":1}},"
"{\"id\":\"x6\",\"type\":\"Button\",\"p\":{\"label\":\"@Reset|Сброс@\",\"sameLine\":true}}]},"
"{\"id\":\"tc\",\"type\":\"TabItem\",\"p\":{\"label\":\"@Colours|Цвета@\"},\"ch\":["
"{\"id\":\"y1\",\"type\":\"ColorEdit\",\"p\":{\"label\":\"@Main colour|Основной цвет@\",\"var\":\"color\"}},"
"{\"id\":\"y2\",\"type\":\"InputInt\",\"p\":{\"label\":\"@Count|Количество@\",\"var\":\"count\"}}]},"
"{\"id\":\"td\",\"type\":\"TabItem\",\"p\":{\"label\":\"@About|О меню@\"},\"ch\":["
"{\"id\":\"z1\",\"type\":\"Text\",\"p\":{\"text\":\"@Made with ImForge|Сделано в ImForge@\",\"kind\":1}}]}]}]}]}",
// 3: floating button + overlay
HEAD("Overlay") "\"vars\":[{\"name\":\"menu_open\",\"type\":\"bool\",\"val\":false},{\"name\":\"esp\",\"type\":\"bool\",\"val\":true},{\"name\":\"speed\",\"type\":\"float\",\"val\":1}],"
"\"theme\":{\"base\":\"dark\",\"colors\":{},\"style\":{}," ANIM_ON "},"
"\"nodes\":[{\"id\":\"wb\",\"type\":\"Window\",\"p\":{\"title\":\"fab\",\"x\":40,\"y\":40,\"w\":120,\"h\":64,\"noTitleBar\":true,\"noResize\":true,\"noScrollbar\":true,\"noBackground\":true,\"autoResize\":true},\"ch\":["
"{\"id\":\"fb\",\"type\":\"Button\",\"p\":{\"label\":\"MENU\",\"variant\":2,\"colA\":\"#5b8cffff\",\"colB\":\"#d05cffff\",\"w\":96,\"h\":44,\"rounding\":22,\"actToggle\":\"menu_open\",\"fxOn\":true,\"fxGlow\":true,\"fxLoop\":2,\"fxLoopAmt\":0.3,\"fxPressScale\":0.92}}]},"
"{\"id\":\"wm\",\"type\":\"Window\",\"p\":{\"title\":\"@Quick menu|Быстрое меню@\",\"x\":40,\"y\":120,\"w\":320,\"h\":240,\"openVar\":\"menu_open\",\"closable\":true,\"noCollapse\":true,\"wfxOpen\":3,\"wfxShadow\":true},\"ch\":["
"{\"id\":\"q1\",\"type\":\"Toggle\",\"p\":{\"label\":\"ESP\",\"var\":\"esp\",\"labelLeft\":true}},"
"{\"id\":\"q2\",\"type\":\"SliderFloat\",\"p\":{\"label\":\"@Speed|Скорость@\",\"var\":\"speed\",\"min\":0.5,\"max\":5,\"variant\":1,\"w\":-1,\"fmt\":\"x%.1f\"}},"
"{\"id\":\"q3\",\"type\":\"Button\",\"p\":{\"label\":\"@Close|Закрыть@\",\"w\":-1,\"actToggle\":\"menu_open\"}}]},"
"{\"id\":\"ww\",\"type\":\"Window\",\"p\":{\"title\":\"watermark\",\"x\":980,\"y\":30,\"w\":260,\"h\":50,\"noTitleBar\":true,\"noResize\":true,\"noMove\":true,\"noScrollbar\":true,\"autoResize\":true,\"bgAlpha\":0.55},\"ch\":["
"{\"id\":\"wc\",\"type\":\"Code\",\"p\":{\"label\":\"watermark\",\"lua\":\"imgui.textFx('ImForge', 'gradient', rgba(91,140,255), rgba(208,92,255))\\nimgui.sameLine()\\nimgui.textDisabled(string.format('| %.0f fps', 1 / math.max(imgui.getDeltaTime(), 0.001)))\"}}]}]}",
// 4: login card
HEAD("Login") "\"vars\":[{\"name\":\"user\",\"type\":\"string\",\"val\":\"\"},{\"name\":\"pass\",\"type\":\"string\",\"val\":\"\"},{\"name\":\"remember\",\"type\":\"bool\",\"val\":true}],"
"\"theme\":{\"base\":\"dark\",\"colors\":{},\"style\":{}," ANIM_ON "},"
"\"nodes\":[{\"id\":\"w1\",\"type\":\"Window\",\"p\":{\"title\":\"login\",\"x\":440,\"y\":160,\"w\":400,\"h\":380,\"center\":true,\"noTitleBar\":true,\"noResize\":true,\"noScrollbar\":true,\"wfxOpen\":2,\"wfxShadow\":true,\"wfxShadowSize\":40,\"wfxGrad\":true,\"wfxParticles\":true,\"wfxPCount\":28,\"sv\":{\"WindowPadding\":[28,26],\"WindowRounding\":18}},\"ch\":["
"{\"id\":\"l1\",\"type\":\"Text\",\"p\":{\"text\":\"@Welcome back|С возвращением@\",\"font\":\"f2\",\"tfx\":1,\"tfxA\":\"#5b8cffff\",\"tfxB\":\"#d05cffff\",\"align\":1}},"
"{\"id\":\"l2\",\"type\":\"Text\",\"p\":{\"text\":\"@Sign in to continue|Войдите, чтобы продолжить@\",\"kind\":2,\"align\":1}},"
"{\"id\":\"l3\",\"type\":\"InputText\",\"p\":{\"label\":\"\",\"var\":\"user\",\"hint\":\"@Username|Логин@\",\"w\":-1,\"gapTop\":14}},"
"{\"id\":\"l4\",\"type\":\"InputText\",\"p\":{\"label\":\"\",\"var\":\"pass\",\"hint\":\"@Password|Пароль@\",\"password\":true,\"w\":-1}},"
"{\"id\":\"l5\",\"type\":\"Checkbox\",\"p\":{\"label\":\"@Remember me|Запомнить меня@\",\"var\":\"remember\",\"variant\":1}},"
"{\"id\":\"l6\",\"type\":\"Button\",\"p\":{\"label\":\"@Sign in|Войти@\",\"variant\":2,\"colA\":\"#5b8cffff\",\"colB\":\"#d05cffff\",\"w\":-1,\"h\":42,\"gapTop\":8,\"actNotify\":\"@Hello, {user}!|Привет, {user}!@\",\"actNotifyKind\":1,\"fxOn\":true,\"fxGlow\":true,\"fxGlowHover\":true,\"fxPressScale\":0.97}},"
"{\"id\":\"l7\",\"type\":\"Text\",\"p\":{\"text\":\"@Forgot password?|Забыли пароль?@\",\"kind\":2,\"align\":1,\"gapTop\":6}}]}]}",
// 5: showcase
HEAD("Showcase") "\"vars\":[{\"name\":\"tab\",\"type\":\"int\",\"val\":0},{\"name\":\"flag\",\"type\":\"bool\",\"val\":true},{\"name\":\"flag2\",\"type\":\"bool\",\"val\":false},{\"name\":\"value\",\"type\":\"float\",\"val\":0.6},{\"name\":\"number\",\"type\":\"int\",\"val\":4},"
"{\"name\":\"choice\",\"type\":\"int\",\"val\":1},{\"name\":\"col\",\"type\":\"color\",\"val\":\"#4f8cffff\"},{\"name\":\"name\",\"type\":\"string\",\"val\":\"ImForge\"},{\"name\":\"seg\",\"type\":\"int\",\"val\":0}],"
"\"theme\":{\"base\":\"dark\",\"colors\":{},\"style\":{}," ANIM_ON "},"
"\"nodes\":[{\"id\":\"w1\",\"type\":\"Window\",\"p\":{\"title\":\"@Animated widgets|Анимированные виджеты@\",\"x\":40,\"y\":40,\"w\":600,\"h\":470,\"noCollapse\":true,\"wfxShadow\":true,\"wfxBorder\":true,\"wfxParticles\":true,\"wfxTopLine\":true,\"wfxGrad\":true,\"wfxGradA\":\"#1b1e30ff\",\"wfxGradB\":\"#11131bff\"},\"ch\":["
"{\"id\":\"nav\",\"type\":\"NavTabs\",\"p\":{\"var\":\"tab\",\"vertical\":true,\"navSize\":150,\"pageAnim\":3},\"ch\":["
"{\"id\":\"p1\",\"type\":\"Page\",\"p\":{\"label\":\"@Controls|Контролы@\"},\"ch\":["
"{\"id\":\"s0\",\"type\":\"Text\",\"p\":{\"text\":\"@Modern controls|Современные контролы@\",\"tfx\":1,\"tfxA\":\"#5b8cffff\",\"tfxB\":\"#d05cffff\",\"font\":\"f2\"}},"
"{\"id\":\"s1\",\"type\":\"Toggle\",\"p\":{\"label\":\"@Toggle switch|Переключатель@\",\"var\":\"flag\"}},"
"{\"id\":\"s2\",\"type\":\"Checkbox\",\"p\":{\"label\":\"@Animated checkbox|Анимированный чекбокс@\",\"var\":\"flag2\",\"variant\":1}},"
"{\"id\":\"s3\",\"type\":\"SliderFloat\",\"p\":{\"label\":\"@Modern slider|Современный слайдер@\",\"var\":\"value\",\"min\":0,\"max\":1,\"variant\":1,\"w\":-1,\"colA\":\"#5b8cffff\",\"colB\":\"#d05cffff\"}},"
"{\"id\":\"s4\",\"type\":\"Segmented\",\"p\":{\"var\":\"seg\",\"items\":[\"@One|Один@\",\"@Two|Два@\",\"@Three|Три@\"],\"w\":-1}},"
"{\"id\":\"s5\",\"type\":\"Row\",\"p\":{},\"ch\":["
"{\"id\":\"s6\",\"type\":\"Button\",\"p\":{\"label\":\"@Gradient|Градиент@\",\"variant\":2,\"colA\":\"#5b8cffff\",\"colB\":\"#d05cffff\",\"w\":130,\"h\":36,\"actNotify\":\"@Value = {value:%.2f}|Значение = {value:%.2f}@\",\"actNotifyKind\":1,\"fxOn\":true,\"fxGlow\":true,\"fxGlowHover\":true,\"fxPressScale\":0.95}},"
"{\"id\":\"s7\",\"type\":\"Button\",\"p\":{\"label\":\"@Outline|Контур@\",\"variant\":3,\"w\":100,\"h\":36,\"onClickLua\":\"vars.value = 0.5\\nnotify('value = 0.5', 'warning')\"}},"
"{\"id\":\"s8\",\"type\":\"Spinner\",\"p\":{}},{\"id\":\"s9\",\"type\":\"Badge\",\"p\":{\"text\":\"PRO\"}}]},"
"{\"id\":\"s10\",\"type\":\"Progress\",\"p\":{\"variant\":1,\"var\":\"value\",\"stripes\":true,\"colA\":\"#5b8cffff\",\"colB\":\"#d05cffff\",\"h\":10}},"
"{\"id\":\"s11\",\"type\":\"Code\",\"p\":{\"label\":\"lua\",\"lua\":\"local x, y = imgui.getCursorScreenPos()\\ndraw.gradient(x, y, x + 200 * vars.value + 8, y + 6, rgba(255,80,80), rgba(255,200,60), 0, 3)\\nimgui.dummy(200, 8)\\nimgui.text('Lua: value = ' .. string.format('%.2f', vars.value))\"}}]},"
"{\"id\":\"p2\",\"type\":\"Page\",\"p\":{\"label\":\"@Text effects|Эффекты текста@\"},\"ch\":["
"{\"id\":\"e1\",\"type\":\"Text\",\"p\":{\"text\":\"@Gradient text|Градиентный текст@\",\"tfx\":1,\"tfxA\":\"#ff5b8cff\",\"tfxB\":\"#ffc85bff\",\"font\":\"f2\"}},"
"{\"id\":\"e2\",\"type\":\"Text\",\"p\":{\"text\":\"@Rainbow text|Радужный текст@\",\"tfx\":2,\"font\":\"f2\"}},"
"{\"id\":\"e3\",\"type\":\"Text\",\"p\":{\"text\":\"@Glowing text|Светящийся текст@\",\"tfx\":3,\"tfxB\":\"#5b8cffff\",\"font\":\"f2\"}},"
"{\"id\":\"e4\",\"type\":\"Text\",\"p\":{\"text\":\"@Wave text|Волна@\",\"tfx\":6,\"font\":\"f2\"}},"
"{\"id\":\"e5\",\"type\":\"Text\",\"p\":{\"text\":\"@Typewriter effect...|Эффект печатной машинки...@\",\"tfx\":5}},"
"{\"id\":\"e6\",\"type\":\"Text\",\"p\":{\"text\":\"@Hello, {name}!|Привет, {name}!@\",\"tfx\":4}},"
"{\"id\":\"e7\",\"type\":\"InputText\",\"p\":{\"label\":\"@Name|Имя@\",\"var\":\"name\",\"w\":200}}]},"
"{\"id\":\"p3\",\"type\":\"Page\",\"p\":{\"label\":\"@Shapes|Фигуры@\"},\"ch\":["
"{\"id\":\"d1\",\"type\":\"Draw\",\"p\":{\"w\":360,\"h\":110,\"shapes\":[{\"k\":\"glow\",\"x\":10,\"y\":14,\"x2\":350,\"y2\":96,\"col\":\"#5b8cff90\",\"size\":16,\"round\":14},{\"k\":\"grad\",\"x\":10,\"y\":14,\"x2\":350,\"y2\":96,\"col\":\"#5b8cffff\",\"col2\":\"#d05cffff\",\"round\":14,\"angle\":20},{\"k\":\"circlef\",\"x\":60,\"y\":55,\"r\":22,\"col\":\"#ffffff30\"},{\"k\":\"text\",\"x\":100,\"y\":46,\"col\":\"#ffffffff\",\"text\":\"@Shapes node|Узел фигур@\"}]}},"
"{\"id\":\"d2\",\"type\":\"Plot\",\"p\":{\"label\":\"\",\"w\":-1,\"h\":70,\"source\":1}}]}]}]},"
"{\"id\":\"w2\",\"type\":\"Window\",\"p\":{\"title\":\"@Standard ImGui|Стандартный ImGui@\",\"x\":670,\"y\":60,\"w\":400,\"h\":430},\"ch\":["
"{\"id\":\"tb\",\"type\":\"TabBar\",\"p\":{},\"ch\":["
"{\"id\":\"i1\",\"type\":\"TabItem\",\"p\":{\"label\":\"@Widgets|Виджеты@\"},\"ch\":["
"{\"id\":\"k1\",\"type\":\"Checkbox\",\"p\":{\"label\":\"@Checkbox|Чекбокс@\",\"var\":\"flag\"}},"
"{\"id\":\"k2\",\"type\":\"SliderFloat\",\"p\":{\"label\":\"@Slider|Слайдер@\",\"var\":\"value\",\"min\":0,\"max\":1}},"
"{\"id\":\"k3\",\"type\":\"SliderInt\",\"p\":{\"label\":\"@Integer|Целое@\",\"var\":\"number\",\"min\":0,\"max\":10}},"
"{\"id\":\"k4\",\"type\":\"Combo\",\"p\":{\"label\":\"@Combo|Список@\",\"var\":\"choice\",\"items\":[\"Legit\",\"Rage\",\"Silent\"]}},"
"{\"id\":\"k5\",\"type\":\"ColorEdit\",\"p\":{\"label\":\"@Colour|Цвет@\",\"var\":\"col\"}},"
"{\"id\":\"k6\",\"type\":\"Separator\",\"p\":{\"text\":\"@Buttons|Кнопки@\"}},"
"{\"id\":\"k7\",\"type\":\"Button\",\"p\":{\"label\":\"@Button|Кнопка@\"}},{\"id\":\"k8\",\"type\":\"Button\",\"p\":{\"label\":\"@Outline|Контур@\",\"variant\":3,\"sameLine\":true}},{\"id\":\"k9\",\"type\":\"Button\",\"p\":{\"label\":\"@Ghost|Прозрачная@\",\"variant\":4,\"sameLine\":true}},"
"{\"id\":\"k10\",\"type\":\"Radio\",\"p\":{\"label\":\"A\",\"var\":\"choice\",\"value\":0}},{\"id\":\"k11\",\"type\":\"Radio\",\"p\":{\"label\":\"B\",\"var\":\"choice\",\"value\":1,\"sameLine\":true}},{\"id\":\"k12\",\"type\":\"Radio\",\"p\":{\"label\":\"C\",\"var\":\"choice\",\"value\":2,\"sameLine\":true}}]},"
"{\"id\":\"i2\",\"type\":\"TabItem\",\"p\":{\"label\":\"@Layout|Вёрстка@\"},\"ch\":["
"{\"id\":\"h1\",\"type\":\"Header\",\"p\":{\"label\":\"@Collapsing header|Сворачиваемый блок@\"},\"ch\":[{\"id\":\"h2\",\"type\":\"Text\",\"p\":{\"text\":\"@Wrapped text inside a collapsing header.|Текст с переносом внутри сворачиваемого блока.@\",\"kind\":1}}]},"
"{\"id\":\"h3\",\"type\":\"Table\",\"p\":{\"columns\":2,\"items\":[\"@Option|Опция@\",\"@Value|Значение@\"],\"rowBg\":true},\"ch\":[{\"id\":\"h4\",\"type\":\"Text\",\"p\":{\"text\":\"value\"}},{\"id\":\"h5\",\"type\":\"Text\",\"p\":{\"text\":\"{value:%.2f}\"}},{\"id\":\"h6\",\"type\":\"Text\",\"p\":{\"text\":\"flag\"}},{\"id\":\"h7\",\"type\":\"Text\",\"p\":{\"text\":\"{flag}\"}}]},"
"{\"id\":\"h8\",\"type\":\"Child\",\"p\":{\"h\":90,\"border\":true},\"ch\":[{\"id\":\"h9\",\"type\":\"Text\",\"p\":{\"text\":\"@Panel (child window)|Панель (дочернее окно)@\"}},{\"id\":\"h10\",\"type\":\"Progress\",\"p\":{\"var\":\"value\"}}]}]}]}]}]}",
};
static const Named kTemplateInfo[] = {
    { "Empty", "Пустой", "One window, a clean start", "Одно окно, чистый старт", ICON_FILE },
    { "Sidebar mod menu", "Мод-меню с сайдбаром", "Animated sidebar, pages, toggles, modern sliders", "Анимированный сайдбар, страницы, тогглы, слайдеры", ICON_COLUMNS },
    { "Classic tabs", "Классические вкладки", "Plain Dear ImGui look with a tab bar", "Обычный вид Dear ImGui с вкладками", ICON_FOLDER },
    { "Floating button + overlay", "Плавающая кнопка + оверлей", "A button that opens the menu, and a watermark", "Кнопка, открывающая меню, и водяной знак", ICON_CIRCLE_DOT },
    { "Login card", "Карточка входа", "Centred card with inputs and effects", "Карточка по центру с полями и эффектами", ICON_LOCK },
    { "Showcase", "Все возможности", "Every widget and effect in one project", "Все виджеты и эффекты в одном проекте", ICON_STAR },
};
int TemplateCount() { return COUNT(kTemplates); }
const Named& TemplateInfo(int i) { return kTemplateInfo[i]; }
JVal MakeTemplate(int i, bool ru) {
    JVal r; std::string s = Localize(kTemplates[i < 0 || i >= COUNT(kTemplates) ? 0 : i], ru);
    if (!ImForge::JParse(s.c_str(), s.size(), r, 0)) r = JVal::MakeObj();
    if (!r.has("theme")) { JVal th = JVal::MakeObj(); r.set("theme", th); }
    JVal* th = r.find("theme");
    if (th && (!th->get("colors") || th->get("colors")->o.empty())) ApplyThemePreset(*th, 0);
    return r;
}
static const char* const kSnippets[] = {
"![{\"type\":\"Separator\",\"p\":{\"text\":\"@Section|Раздел@\"}},{\"type\":\"Toggle\",\"p\":{\"label\":\"@Option 1|Опция 1@\",\"var\":\"option\"}},{\"type\":\"Toggle\",\"p\":{\"label\":\"@Option 2|Опция 2@\",\"var\":\"option_b\"}},{\"type\":\"Toggle\",\"p\":{\"label\":\"@Option 3|Опция 3@\",\"var\":\"option_c\"}}]",
"![{\"type\":\"SliderFloat\",\"p\":{\"label\":\"@Strength|Сила@\",\"var\":\"strength\",\"min\":0,\"max\":1,\"variant\":1,\"w\":-1}},{\"type\":\"SliderInt\",\"p\":{\"label\":\"@Amount|Количество@\",\"var\":\"amount\",\"min\":0,\"max\":100,\"variant\":1,\"w\":-1}}]",
"![{\"type\":\"Row\",\"p\":{},\"ch\":[{\"type\":\"Button\",\"p\":{\"label\":\"@Apply|Применить@\",\"variant\":2,\"colA\":\"#5b8cffff\",\"colB\":\"#d05cffff\",\"w\":130,\"h\":36,\"actNotify\":\"@Applied|Применено@\",\"actNotifyKind\":1,\"fxOn\":true,\"fxGlow\":true,\"fxGlowHover\":true,\"fxPressScale\":0.95}},{\"type\":\"Button\",\"p\":{\"label\":\"@Cancel|Отмена@\",\"variant\":3,\"w\":110,\"h\":36}}]}]",
"![{\"type\":\"Child\",\"p\":{\"h\":120,\"border\":true},\"ch\":[{\"type\":\"Text\",\"p\":{\"text\":\"@Card title|Заголовок карточки@\",\"tfx\":1}},{\"type\":\"Text\",\"p\":{\"text\":\"@A panel with a border. Put any widgets inside.|Панель с рамкой. Внутрь можно положить любые виджеты.@\",\"kind\":1}}]}]",
"![{\"type\":\"Text\",\"p\":{\"text\":\"@Mode|Режим@\",\"kind\":2}},{\"type\":\"Radio\",\"p\":{\"label\":\"@Low|Низкий@\",\"var\":\"mode\",\"value\":0}},{\"type\":\"Radio\",\"p\":{\"label\":\"@Medium|Средний@\",\"var\":\"mode\",\"value\":1,\"sameLine\":true}},{\"type\":\"Radio\",\"p\":{\"label\":\"@High|Высокий@\",\"var\":\"mode\",\"value\":2,\"sameLine\":true}}]",
"![{\"type\":\"Button\",\"p\":{\"label\":\"@Open popup|Открыть попап@\",\"actOpenPopup\":\"my_popup\"}},{\"type\":\"Popup\",\"p\":{\"popupId\":\"my_popup\"},\"ch\":[{\"type\":\"Text\",\"p\":{\"text\":\"@Are you sure?|Вы уверены?@\"}},{\"type\":\"Row\",\"p\":{},\"ch\":[{\"type\":\"Button\",\"p\":{\"label\":\"@Yes|Да@\",\"w\":90,\"actClosePopup\":true,\"actNotify\":\"@Done|Готово@\",\"actNotifyKind\":1}},{\"type\":\"Button\",\"p\":{\"label\":\"@No|Нет@\",\"w\":90,\"actClosePopup\":true}}]}]}]",
"![{\"type\":\"Table\",\"p\":{\"columns\":2,\"items\":[\"@Name|Название@\",\"@Value|Значение@\"],\"rowBg\":true},\"ch\":[{\"type\":\"Text\",\"p\":{\"text\":\"FPS\"}},{\"type\":\"Text\",\"p\":{\"text\":\"60\"}},{\"type\":\"Text\",\"p\":{\"text\":\"Ping\"}},{\"type\":\"Text\",\"p\":{\"text\":\"24 ms\"}}]}]",
"![{\"type\":\"ColorEdit\",\"p\":{\"label\":\"@Colour|Цвет@\",\"var\":\"color\",\"noInputs\":true}},{\"type\":\"Text\",\"p\":{\"text\":\"@Pick a colour|Выберите цвет@\",\"kind\":2,\"sameLine\":true}}]",
"![{\"type\":\"Code\",\"p\":{\"label\":\"fps\",\"lua\":\"local fps = 1 / math.max(imgui.getDeltaTime(), 0.001)\\nimgui.textColored(fps > 50 and rgba(90,220,130) or rgba(240,90,90), string.format('%.0f FPS', fps))\"}}]",
"![{\"type\":\"Code\",\"p\":{\"label\":\"draw\",\"lua\":\"local x, y = imgui.getCursorScreenPos()\\nlocal w = imgui.getContentRegionAvail()\\nlocal t = imgui.getTime()\\nfor i = 0, 11 do\\n  local h = 10 + 22 * (0.5 + 0.5 * math.sin(t * 3 + i * 0.6))\\n  draw.rectFilled(x + i * (w / 12), y + 40 - h, x + i * (w / 12) + w / 12 - 4, y + 40, hsv(i / 12 + t * 0.1, 0.7, 1), 3)\\nend\\nimgui.dummy(w, 44)\"}}]",
};
static const Named kSnippetInfo[] = {
    { "Section with toggles", "Раздел с тогглами", "", "", ICON_TOGGLE }, { "Modern sliders", "Современные слайдеры", "", "", ICON_SLIDERS }, { "Button row", "Ряд кнопок", "", "", ICON_GRIP_LINES },
    { "Card", "Карточка", "", "", ICON_OBJECT_GROUP }, { "Radio group", "Группа радиокнопок", "", "", ICON_CIRCLE_DOT }, { "Button + popup", "Кнопка + попап", "", "", ICON_COMMENT },
    { "Stats table", "Таблица статистики", "", "", ICON_TABLE }, { "Colour row", "Строка с цветом", "", "", ICON_DROPLET }, { "Lua: FPS counter", "Lua: счётчик FPS", "", "", ICON_CODE }, { "Lua: equalizer", "Lua: эквалайзер", "", "", ICON_CHART },
};
int SnippetCount() { return COUNT(kSnippets); }
const Named& SnippetInfo(int i) { return kSnippetInfo[i]; }
std::string SnippetJson(int i, bool ru) { return Localize(kSnippets[i < 0 || i >= COUNT(kSnippets) ? 0 : i], ru); }

} // namespace Doc
