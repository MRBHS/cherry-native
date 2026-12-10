# Super Mario Galaxy 2 (`0100FD8022DAA000`)

Versions 1.0.0 (v0), 1.3.1 (v327680) and 1.4.0 (v393216). The game itself is described in [dm/games/0100FD8022DAA000](../../../../dm/games/0100FD8022DAA000/README.md) (Mac and iPhone); this note is the Android part.

The game draws with Vulkan itself (NERD's Hagi Wii layer, SPIR-V made at run time), so it takes the guest Vulkan path as Hades does (`dm/gfx/vk_android/vka_guest.c`): the `guest_vulkan` row lists the `main` builds it is allowed for, and there is no shader step. All listed versions have the same `subsdk0` and `sdk`, so the SDK-wide cuts reach each of them.

It needs the fixes in `vka_guest.c`, `vka_guest_nonuniform.h` and `vka_guest_rpsplit.h`. They are grutamu's, from [igawa6/peanuts-native#1290](https://github.com/igawa6/peanuts-native/pull/1290) (MIT), as are the profile's Android rows for the later versions.

- **1.0.0:** title, file select and the opening storybook, about two minutes, at 60 fps on a Galaxy Z Fold (Snapdragon SM8850, Android 17, Turnip). Later levels are not checked.
- **Later versions:** run by grutamu on an AYN Thor with Turnip 27.0.0-R2 (see the pull request above). Not run in Cherry.
- **Qualcomm's own driver:** grutamu saw a crash at the first indexed draw. Use Turnip.
