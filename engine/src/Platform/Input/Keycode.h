#pragma once

namespace Zafkiel
{
enum class Scancode : int32
{
    Unknown = 0,
    A = 4,
    B = 5,
    C = 6,
    D = 7,
    E = 8,
    F = 9,
    G = 10,
    H = 11,
    I = 12,
    J = 13,
    K = 14,
    L = 15,
    M = 16,
    N = 17,
    O = 18,
    P = 19,
    Q = 20,
    R = 21,
    S = 22,
    T = 23,
    U = 24,
    V = 25,
    W = 26,
    X = 27,
    Y = 28,
    Z = 29,

    Num1 = 30,
    Num2 = 31,
    Num3 = 32,
    Num4 = 33,
    Num5 = 34,
    Num6 = 35,
    Num7 = 36,
    Num8 = 37,
    Num9 = 38,
    Num0 = 39,

    Return = 40,
    Escape = 41,
    Backspace = 42,
    Tab = 43,
    Space = 44,

    Minus = 45,
    Equals = 46,
    Leftbracket = 47,
    Rightbracket = 48,
    Backslash = 49,
    Nonushash = 50,
    Semicolon = 51,
    APostrophe = 52,
    Grave = 53,
    Comma = 54,
    Period = 55,
    Slash = 56,

    Capslock = 57,

    F1 = 58,
    F2 = 59,
    F3 = 60,
    F4 = 61,
    F5 = 62,
    F6 = 63,
    F7 = 64,
    F8 = 65,
    F9 = 66,
    F10 = 67,
    F11 = 68,
    F12 = 69,

    Printscreen = 70,
    Scrolllock = 71,
    Pause = 72,
    Insert = 73,
    Home = 74,
    Pageup = 75,
    Delete = 76,
    End = 77,
    Pagedown = 78,
    Right = 79,
    Left = 80,
    Down = 81,
    Up = 82,

    NumlockClear = 83,
    KP_Divide = 84,
    KP_Multiply = 85,
    KP_Minus = 86,
    KP_Plus = 87,
    KP_Enter = 88,
    KP_1 = 89,
    KP_2 = 90,
    KP_3 = 91,
    KP_4 = 92,
    KP_5 = 93,
    KP_6 = 94,
    KP_7 = 95,
    KP_8 = 96,
    KP_9 = 97,
    KP_0 = 98,
    KP_Period = 99,

    // NONUSBACKSLASH = 100,
    // Application = 101,
    // POweR = 102,
    // KP_Equals = 103,
    // F13 = 104,
    // F14 = 105,
    // F15 = 106,
    // F16 = 107,
    // F17 = 108,
    // F18 = 109,
    // F19 = 110,
    // F20 = 111,
    // F21 = 112,
    // F22 = 113,
    // F23 = 114,
    // F24 = 115,
    // Execute = 116,
    // Help = 117,
    // Menu = 118,
    // Select = 119,
    // Stop = 120,
    // Again = 121,
    // Undo = 122,
    // Cut = 123,
    // Copy = 124,
    // Paste = 125,
    // Find = 126,
    // Mute = 127,
    // VolumeUp = 128,
    // VolumeDown = 129,
    // KP_Comma = 133,
    // KP_EqualSAS400 = 134,

    // INTERNATIONAL1 = 135,
    // INTERNATIONAL2 = 136,
    // INTERNATIONAL3 = 137,
    // INTERNATIONAL4 = 138,
    // INTERNATIONAL5 = 139,
    // INTERNATIONAL6 = 140,
    // INTERNATIONAL7 = 141,
    // INTERNATIONAL8 = 142,
    // INTERNATIONAL9 = 143,
    // LANG1 = 144,
    // LANG2 = 145,
    // LANG3 = 146,
    // LANG4 = 147,
    // LANG5 = 148,
    // LANG6 = 149,
    // LANG7 = 150,
    // LANG8 = 151,
    // LANG9 = 152,

    // ALTERASE = 153,
    // SYSREQ = 154,
    // CANCEL = 155,
    // CLEAR = 156,
    // PRIOR = 157,
    // RETURN2 = 158,
    // SEPARATOR = 159,
    // OUT = 160,
    // OPER = 161,
    // CLEARAGAIN = 162,
    // CRSEL = 163,
    // EXSEL = 164,

    // KP_00 = 176,
    // KP_000 = 177,
    // THOUSANDSSEPARATOR = 178,
    // DECIMALSEPARATOR = 179,
    // CURRENCYUNIT = 180,
    // CURRENCYSUBUNIT = 181,
    // KP_LEFTPAREN = 182,
    // KP_RIGHTPAREN = 183,
    // KP_LEFTBRACE = 184,
    // KP_RIGHTBRACE = 185,
    // KP_TAB = 186,
    // KP_BACKSPACE = 187,
    // KP_A = 188,
    // KP_B = 189,
    // KP_C = 190,
    // KP_D = 191,
    // KP_E = 192,
    // KP_F = 193,
    // KP_XOR = 194,
    // KP_POWER = 195,
    // KP_PERCENT = 196,
    // KP_LESS = 197,
    // KP_GREATER = 198,
    // KP_AMPERSAND = 199,
    // KP_DBLAMPERSAND = 200,
    // KP_VERTICALBAR = 201,
    // KP_DBLVERTICALBAR = 202,
    // KP_COLON = 203,
    // KP_HASH = 204,
    // KP_SPACE = 205,
    // KP_AT = 206,
    // KP_EXCLAM = 207,
    // KP_MEMSTORE = 208,
    // KP_MEMRECALL = 209,
    // KP_MEMCLEAR = 210,
    // KP_MEMADD = 211,
    // KP_MEMSUBTRACT = 212,
    // KP_MEMMULTIPLY = 213,
    // KP_MEMDIVIDE = 214,
    // KP_PLUSMINUS = 215,
    // KP_CLEAR = 216,
    // KP_CLEARENTRY = 217,
    // KP_BINARY = 218,
    // KP_OCTAL = 219,
    // KP_DECIMAL = 220,
    // KP_HEXADECIMAL = 221,

    LCTRL = 224,
    LSHIFT = 225,
    LALT = 226,
    LGUI = 227,
    RCTRL = 228,
    RSHIFT = 229,
    RALT = 230,
    RGUI = 231,

    // MODE = 257,

    // SLEEP = 258,
    // WAKE = 259,

    // CHANNEL_INCREMENT = 260,
    // CHANNEL_DECREMENT = 261,

    // MEDIA_PLAY = 262,
    // MEDIA_PAUSE = 263,
    // MEDIA_RECORD = 264,
    // MEDIA_FAST_FORWARD = 265,
    // MEDIA_REWIND = 266,
    // MEDIA_NEXT_TRACK = 267,
    // MEDIA_PREVIOUS_TRACK = 268,
    // MEDIA_STOP = 269,
    // MEDIA_EJECT = 270,
    // MEDIA_PLAY_PAUSE = 271,
    // MEDIA_SELECT = 272,

    // AC_NEW = 273,
    // AC_OPEN = 274,
    // AC_CLOSE = 275,
    // AC_EXIT = 276,
    // AC_SAVE = 277,
    // AC_PRINT = 278,
    // AC_PROPERTIES = 279,

    // AC_SEARCH = 280,
    // AC_HOME = 281,
    // AC_BACK = 282,
    // AC_FORWARD = 283,
    // AC_STOP = 284,
    // AC_REFRESH = 285,
    // AC_BOOKMARKS = 286,

    // SOFTLEFT = 287,
    // SOFTRIGHT = 288,
    // CALL = 289,
    // ENDCALL = 290,

    // RESERVED = 400,

    // COUNT = 512
};

enum class KeyModifier : uint16
{
    None       = 0x0000u,
    LeftShift  = 0x0001u,
    RightShift = 0x0002u,
    Level5     = 0x0004u,
    LeftCtrl   = 0x0040u,
    RightCtrl  = 0x0080u,
    LeftAlt    = 0x0100u,
    RightAlt   = 0x0200u,
    LeftGui    = 0x0400u,
    RightGui   = 0x0800u,
    NumLock    = 0x1000u,
    CapsLock   = 0x2000u,
    Mode       = 0x4000u,
    ScrollLock = 0x8000u,

    Ctrl  = 0x00c0u,
    Shift = 0x0003u,
    Alt   = 0x0300u,
    Gui   = 0x0c00u,
};

constexpr KeyModifier operator|(KeyModifier lhs, KeyModifier rhs)
{
    return static_cast<KeyModifier>(static_cast<uint16>(lhs) | static_cast<uint16>(rhs));
}

constexpr KeyModifier operator&(KeyModifier lhs, KeyModifier rhs)
{
    return static_cast<KeyModifier>(static_cast<uint16>(lhs) & static_cast<uint16>(rhs));
}

constexpr bool HasAnyModifier(KeyModifier value, KeyModifier flags)
{
    return (static_cast<uint16>(value) & static_cast<uint16>(flags)) != 0;
}

enum class KeyCode : uint32
{
    Unknown = 0x00000000u,            /**< 0 */
    Return = 0x0000000du,             /**< '\r' */
    Escape = 0x0000001bu,             /**< '\x1B' */
    Backspace = 0x00000008u,          /**< '\b' */
    Tab = 0x00000009u,                /**< '\t' */
    Space = 0x00000020u,              /**< ' ' */
    Exclaim = 0x00000021u,            /**< '!' */
    DblApostrophe = 0x00000022u,      /**< '"' */
    Hash = 0x00000023u,               /**< '#' */
    Dollar = 0x00000024u,             /**< '$' */
    Percent = 0x00000025u,            /**< '%' */
    Ampersand = 0x00000026u,          /**< '&' */
    Apostrophe = 0x00000027u,         /**< '\'' */
    LeftParen = 0x00000028u,          /**< '(' */
    RightParen = 0x00000029u,         /**< ')' */
    Asterisk = 0x0000002au,           /**< '*' */
    Plus = 0x0000002bu,               /**< '+' */
    Comma = 0x0000002cu,              /**< ',' */
    Minus = 0x0000002du,              /**< '-' */
    Period = 0x0000002eu,             /**< '.' */
    Slash = 0x0000002fu,              /**< '/' */
    Zero = 0x00000030u,               /**< '0' */
    One = 0x00000031u,                /**< '1' */
    Two = 0x00000032u,                /**< '2' */
    Three = 0x00000033u,              /**< '3' */
    Four = 0x00000034u,               /**< '4' */
    Five = 0x00000035u,               /**< '5' */
    Six = 0x00000036u,                /**< '6' */
    Seven = 0x00000037u,              /**< '7' */
    Eight = 0x00000038u,              /**< '8' */
    Nine = 0x00000039u,               /**< '9' */
    Colon = 0x0000003au,              /**< ':' */
    Semicolon = 0x0000003bu,          /**< ';' */
    Less = 0x0000003cu,               /**< '<' */
    Equals = 0x0000003du,             /**< '=' */
    Greater = 0x0000003eu,            /**< '>' */
    Question = 0x0000003fu,           /**< '?' */
    At = 0x00000040u,                 /**< '@' */
    LeftBracket = 0x0000005bu,        /**< '[' */
    Backslash = 0x0000005cu,          /**< '\\' */
    RightBracket = 0x0000005du,       /**< ']' */
    Caret = 0x0000005eu,              /**< '^' */
    Underscore = 0x0000005fu,         /**< '_' */
    Grave = 0x00000060u,              /**< '`' */
    A = 0x00000061u,                  /**< 'a' */
    B = 0x00000062u,                  /**< 'b' */
    C = 0x00000063u,                  /**< 'c' */
    D = 0x00000064u,                  /**< 'd' */
    E = 0x00000065u,                  /**< 'e' */
    F = 0x00000066u,                  /**< 'f' */
    G = 0x00000067u,                  /**< 'g' */
    H = 0x00000068u,                  /**< 'h' */
    I = 0x00000069u,                  /**< 'i' */
    J = 0x0000006au,                  /**< 'j' */
    K = 0x0000006bu,                  /**< 'k' */
    L = 0x0000006cu,                  /**< 'l' */
    M = 0x0000006du,                  /**< 'm' */
    N = 0x0000006eu,                  /**< 'n' */
    O = 0x0000006fu,                  /**< 'o' */
    P = 0x00000070u,                  /**< 'p' */
    Q = 0x00000071u,                  /**< 'q' */
    R = 0x00000072u,                  /**< 'r' */
    S = 0x00000073u,                  /**< 's' */
    T = 0x00000074u,                  /**< 't' */
    U = 0x00000075u,                  /**< 'u' */
    V = 0x00000076u,                  /**< 'v' */
    W = 0x00000077u,                  /**< 'w' */
    X = 0x00000078u,                  /**< 'x' */
    Y = 0x00000079u,                  /**< 'y' */
    Z = 0x0000007au,                  /**< 'z' */
    LeftBrace = 0x0000007bu,          /**< '{' */
    Pipe = 0x0000007cu,               /**< '|' */
    RightBrace = 0x0000007du,         /**< '}' */
    Tilde = 0x0000007eu,              /**< '~' */
    Delete = 0x0000007fu,             /**< '\x7F' */
    PlusMinus = 0x000000b1u,          /**< '\xB1' */
    CapsLock = 0x40000039u,           /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_CAPSLOCK) */
    F1 = 0x4000003au,                 /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F1) */
    F2 = 0x4000003bu,                 /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F2) */
    F3 = 0x4000003cu,                 /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F3) */
    F4 = 0x4000003du,                 /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F4) */
    F5 = 0x4000003eu,                 /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F5) */
    F6 = 0x4000003fu,                 /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F6) */
    F7 = 0x40000040u,                 /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F7) */
    F8 = 0x40000041u,                 /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F8) */
    F9 = 0x40000042u,                 /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F9) */
    F10 = 0x40000043u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F10) */
    F11 = 0x40000044u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F11) */
    F12 = 0x40000045u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F12) */
    PrintScreen = 0x40000046u,        /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_PRINTSCREEN) */
    ScrollLock = 0x40000047u,         /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_SCROLLLOCK) */
    Pause = 0x40000048u,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_PAUSE) */
    Insert = 0x40000049u,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_INSERT) */
    Home = 0x4000004au,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_HOME) */
    PageUp = 0x4000004bu,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_PAGEUP) */
    End = 0x4000004du,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_END) */
    PageDown = 0x4000004eu,           /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_PAGEDOWN) */
    Right = 0x4000004fu,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RIGHT) */
    Left = 0x40000050u,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LEFT) */
    Down = 0x40000051u,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_DOWN) */
    Up = 0x40000052u,                 /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_UP) */
    NumLockClear = 0x40000053u,       /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_NUMLOCKCLEAR) */
    KpDivide = 0x40000054u,           /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_DIVIDE) */
    KpMultiply = 0x40000055u,         /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_MULTIPLY) */
    KpMinus = 0x40000056u,            /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_MINUS) */
    KpPlus = 0x40000057u,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_PLUS) */
    KpEnter = 0x40000058u,            /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_ENTER) */
    Kp1 = 0x40000059u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_1) */
    Kp2 = 0x4000005au,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_2) */
    Kp3 = 0x4000005bu,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_3) */
    Kp4 = 0x4000005cu,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_4) */
    Kp5 = 0x4000005du,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_5) */
    Kp6 = 0x4000005eu,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_6) */
    Kp7 = 0x4000005fu,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_7) */
    Kp8 = 0x40000060u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_8) */
    Kp9 = 0x40000061u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_9) */
    Kp0 = 0x40000062u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_0) */
    KpPeriod = 0x40000063u,           /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_PERIOD) */
    Application = 0x40000065u,        /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_APPLICATION) */
    Power = 0x40000066u,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_POWER) */
    KpEquals = 0x40000067u,           /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_EQUALS) */
    F13 = 0x40000068u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F13) */
    F14 = 0x40000069u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F14) */
    F15 = 0x4000006au,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F15) */
    F16 = 0x4000006bu,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F16) */
    F17 = 0x4000006cu,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F17) */
    F18 = 0x4000006du,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F18) */
    F19 = 0x4000006eu,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F19) */
    F20 = 0x4000006fu,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F20) */
    F21 = 0x40000070u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F21) */
    F22 = 0x40000071u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F22) */
    F23 = 0x40000072u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F23) */
    F24 = 0x40000073u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F24) */
    Execute = 0x40000074u,            /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_EXECUTE) */
    Help = 0x40000075u,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_HELP) */
    Menu = 0x40000076u,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_MENU) */
    Select = 0x40000077u,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_SELECT) */
    Stop = 0x40000078u,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_STOP) */
    Again = 0x40000079u,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AGAIN) */
    Undo = 0x4000007au,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_UNDO) */
    Cut = 0x4000007bu,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_CUT) */
    Copy = 0x4000007cu,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_COPY) */
    Paste = 0x4000007du,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_PASTE) */
    Find = 0x4000007eu,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_FIND) */
    Mute = 0x4000007fu,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_MUTE) */
    VolumeUp = 0x40000080u,           /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_VOLUMEUP) */
    VolumeDown = 0x40000081u,         /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_VOLUMEDOWN) */
    KpComma = 0x40000085u,            /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_COMMA) */
    KpEqualsAs400 = 0x40000086u,      /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_EQUALSAS400) */
    AltErase = 0x40000099u,           /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_ALTERASE) */
    SysReq = 0x4000009au,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_SYSREQ) */
    Cancel = 0x4000009bu,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_CANCEL) */
    Clear = 0x4000009cu,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_CLEAR) */
    Prior = 0x4000009du,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_PRIOR) */
    Return2 = 0x4000009eu,            /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RETURN2) */
    Separator = 0x4000009fu,          /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_SEPARATOR) */
    Out = 0x400000a0u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_OUT) */
    Oper = 0x400000a1u,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_OPER) */
    ClearAgain = 0x400000a2u,         /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_CLEARAGAIN) */
    CrSel = 0x400000a3u,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_CRSEL) */
    ExSel = 0x400000a4u,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_EXSEL) */
    Kp00 = 0x400000b0u,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_00) */
    Kp000 = 0x400000b1u,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_000) */
    ThousandsSeparator = 0x400000b2u, /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_THOUSANDSSEPARATOR) */
    DecimalSeparator = 0x400000b3u,   /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_DECIMALSEPARATOR) */
    CurrencyUnit = 0x400000b4u,       /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_CURRENCYUNIT) */
    CurrencySubunit = 0x400000b5u,    /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_CURRENCYSUBUNIT) */
    KpLeftParen = 0x400000b6u,        /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_LEFTPAREN) */
    KpRightParen = 0x400000b7u,       /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_RIGHTPAREN) */
    KpLeftBrace = 0x400000b8u,        /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_LEFTBRACE) */
    KpRightBrace = 0x400000b9u,       /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_RIGHTBRACE) */
    KpTab = 0x400000bau,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_TAB) */
    KpBackspace = 0x400000bbu,        /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_BACKSPACE) */
    KpA = 0x400000bcu,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_A) */
    KpB = 0x400000bdu,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_B) */
    KpC = 0x400000beu,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_C) */
    KpD = 0x400000bfu,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_D) */
    KpE = 0x400000c0u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_E) */
    KpF = 0x400000c1u,                /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_F) */
    KpXor = 0x400000c2u,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_XOR) */
    KpPower = 0x400000c3u,            /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_POWER) */
    KpPercent = 0x400000c4u,          /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_PERCENT) */
    KpLess = 0x400000c5u,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_LESS) */
    KpGreater = 0x400000c6u,          /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_GREATER) */
    KpAmpersand = 0x400000c7u,        /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_AMPERSAND) */
    KpDblAmpersand = 0x400000c8u,     /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_DBLAMPERSAND) */
    KpVerticalBar = 0x400000c9u,      /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_VERTICALBAR) */
    KpDblVerticalBar = 0x400000cau,   /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_DBLVERTICALBAR) */
    KpColon = 0x400000cbu,            /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_COLON) */
    KpHash = 0x400000ccu,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_HASH) */
    KpSpace = 0x400000cdu,            /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_SPACE) */
    KpAt = 0x400000ceu,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_AT) */
    KpExclam = 0x400000cfu,           /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_EXCLAM) */
    KpMemStore = 0x400000d0u,         /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_MEMSTORE) */
    KpMemRecall = 0x400000d1u,        /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_MEMRECALL) */
    KpMemClear = 0x400000d2u,         /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_MEMCLEAR) */
    KpMemAdd = 0x400000d3u,           /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_MEMADD) */
    KpMemSubtract = 0x400000d4u,      /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_MEMSUBTRACT) */
    KpMemMultiply = 0x400000d5u,      /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_MEMMULTIPLY) */
    KpMemDivide = 0x400000d6u,        /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_MEMDIVIDE) */
    KpPlusMinus = 0x400000d7u,        /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_PLUSMINUS) */
    KpClear = 0x400000d8u,            /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_CLEAR) */
    KpClearEntry = 0x400000d9u,       /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_CLEARENTRY) */
    KpBinary = 0x400000dau,           /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_BINARY) */
    KpOctal = 0x400000dbu,            /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_OCTAL) */
    KpDecimal = 0x400000dcu,          /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_DECIMAL) */
    KpHexadecimal = 0x400000ddu,      /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_HEXADECIMAL) */
    LCtrl = 0x400000e0u,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LCTRL) */
    LShift = 0x400000e1u,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LSHIFT) */
    LAlt = 0x400000e2u,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LALT) */
    LGui = 0x400000e3u,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LGUI) */
    RCtrl = 0x400000e4u,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RCTRL) */
    RShift = 0x400000e5u,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RSHIFT) */
    RAlt = 0x400000e6u,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RALT) */
    RGui = 0x400000e7u,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RGUI) */
    Mode = 0x40000101u,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_MODE) */
    Sleep = 0x40000102u,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_SLEEP) */
    Wake = 0x40000103u,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_WAKE) */
    ChannelIncrement = 0x40000104u,   /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_CHANNEL_INCREMENT) */
    ChannelDecrement = 0x40000105u,   /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_CHANNEL_DECREMENT) */
    MediaPlay = 0x40000106u,          /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_MEDIA_PLAY) */
    MediaPause = 0x40000107u,         /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_MEDIA_PAUSE) */
    MediaRecord = 0x40000108u,        /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_MEDIA_RECORD) */
    MediaFastForward = 0x40000109u,   /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_MEDIA_FAST_FORWARD) */
    MediaRewind = 0x4000010au,        /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_MEDIA_REWIND) */
    MediaNextTrack = 0x4000010bu,     /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_MEDIA_NEXT_TRACK) */
    MediaPreviousTrack = 0x4000010cu, /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_MEDIA_PREVIOUS_TRACK) */
    MediaStop = 0x4000010du,          /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_MEDIA_STOP) */
    MediaEject = 0x4000010eu,         /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_MEDIA_EJECT) */
    MediaPlayPause = 0x4000010fu,     /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_MEDIA_PLAY_PAUSE) */
    MediaSelect = 0x40000110u,        /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_MEDIA_SELECT) */
    AcNew = 0x40000111u,              /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AC_NEW) */
    AcOpen = 0x40000112u,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AC_OPEN) */
    AcClose = 0x40000113u,            /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AC_CLOSE) */
    AcExit = 0x40000114u,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AC_EXIT) */
    AcSave = 0x40000115u,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AC_SAVE) */
    AcPrint = 0x40000116u,            /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AC_PRINT) */
    AcProperties = 0x40000117u,       /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AC_PROPERTIES) */
    AcSearch = 0x40000118u,           /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AC_SEARCH) */
    AcHome = 0x40000119u,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AC_HOME) */
    AcBack = 0x4000011au,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AC_BACK) */
    AcForward = 0x4000011bu,          /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AC_FORWARD) */
    AcStop = 0x4000011cu,             /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AC_STOP) */
    AcRefresh = 0x4000011du,          /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AC_REFRESH) */
    AcBookmarks = 0x4000011eu,        /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_AC_BOOKMARKS) */
    SoftLeft = 0x4000011fu,           /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_SOFTLEFT) */
    SoftRight = 0x40000120u,          /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_SOFTRIGHT) */
    Call = 0x40000121u,               /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_CALL) */
    EndCall = 0x40000122u,            /**< SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_ENDCALL) */
    LeftTab = 0x20000001u,            /**< Extended key Left Tab */
    Level5Shift = 0x20000002u,        /**< Extended key Level 5 Shift */
    MultiKeyCompose = 0x20000003u,    /**< Extended key Multi-key Compose */
    LMeta = 0x20000004u,              /**< Extended key Left Meta */
    RMeta = 0x20000005u,              /**< Extended key Right Meta */
    LHyper = 0x20000006u,             /**< Extended key Left Hyper */
    RHyper = 0x20000007u,             /**< Extended key Right Hyper */
};

enum class MouseButton
{
    None,
    Left,
    Middle,
    Right
};

}
