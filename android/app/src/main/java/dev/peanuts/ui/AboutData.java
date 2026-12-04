package dev.peanuts.ui;

/**
 * What Settings › About lists (EVOLVED: 288 part D). Every link and license is the one this repository records (NOTICE, android/NOTICE.md, dm/third_party/README.md,
 * docs/reference/rendering.md, the source comments of the ports); an item the repository has no link for is shown without one (NOTAS_288.md lists them).
 * The full notices ("All notices") are the app's license notice, android/NOTICE.md, shown inside the app by the Licenses row's own page.
 */
final class AboutData {
    private AboutData() {}

    static final String MADE_BY_NAME = "Autoridade Tech";
    static final String NOTICES = "app:notices";   // (AboutPage: shown inside the app from assets/notices/, not a web page)

    /** Credits: the projects this one is built from: name, author, page (null: not in the repository) */
    static final String[][] CREDITS = {
            {"Banana Native", "moceure", "https://git.eden-emu.dev/moceure/BananaNative"},
            {"Peanuts Native", "igawa6", "https://github.com/igawa6/peanuts-native"},
            {"nxnative", "seedds", "https://github.com/seedds/nxnative"},
            {"Anka Native", "EddizEge", "https://github.com/EddizEge/AnkaNative"},
            {"Swap2-Native", null, null},
            {"Swap2-Native (Erick)", "erickmendes22", "https://github.com/erickmendes22/Swap2-Native"},
            {"Eden", "the first-run assistant's flow (DEF-B B4: the idea only, no code; Eden is GPL-3.0)", "https://git.eden-emu.dev/eden-emu/eden"},
    };

    /** Licenses: name, what it is, its license, its page */
    static final String[][] LICENSES = {
            {"Banana Native", "moceure (0.3.54)", "MIT", "https://git.eden-emu.dev/moceure/BananaNative"},
            {"nxnative", "seedds", "MIT", "https://github.com/seedds/nxnative"},
            {"Peanuts Native", "igawa6 (0.1.10): the launcher interface, the Switch 1 importer, the resolution scale", "MIT", "https://github.com/igawa6/peanuts-native"},
            {"Anka Native", "EddizEge: file-backed pools, ground detail, the gmem merge", "MIT", "https://github.com/EddizEge/AnkaNative"},
            {"Swap2-Native (Erick)", "erickmendes22: the Ocarina of Time optimizations", "MIT", "https://github.com/erickmendes22/Swap2-Native"},
            {"Eden Duo", "The companions' runtime", "Its notice", "https://github.com/igawa6/eden-duo"},
            {"Frame generation", "From Eden and lsfg-vk", "GPL-3.0-or-later", null},
            {"FidelityFX FSR 1", "The FSR upscaler", "MIT", null},
            {"Snapdragon GSR 2", "Qualcomm Game Super Resolution 2 passes", "BSD-3-Clause", null},
            {"libadrenotools", "Loads a custom GPU driver", "BSD-2", null},
            {"Zstandard", "Unpacks the shader library", "BSD", null},
            {"Noto Sans", "The font games fall back to", "OFL-1.1", null},
            {"Ryujinx", "Shader translation, the default Miis", "MIT", null},
            {"nx2android", "Some fixes, adapted", "MIT", "https://github.com/shirai91/nx2android"},
            {"vee", "The Miis' colours and face layout", "MIT", "https://github.com/j0lol/vee"},
            {"bcdec", "Unpacks the Mii parts' textures", "MIT", "https://github.com/iOrange/bcdec"},
            {"stb", "Sean Barrett's image code", "Public domain / MIT", null},
            {"ACNH 60 FPS + SpeedFix", "tmouh's 60 fps for Animal Crossing", "CC BY-NC 4.0", "https://github.com/tmouh/acnh-60fps"},
            {"All notices", "This app's full license notices", "Read", NOTICES},
    };
}
