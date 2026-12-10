# Optional accelerator for patch_nso.py on macOS.
librewrite_scan.dylib: rewrite_scan.c Makefile
	$(CC) $(CPPFLAGS) $(CFLAGS) -O3 -Wall -Wextra -std=c11 -DREWRITE_SOURCE_SHA256='"$(word 1,$(shell shasum -a 256 $<))"' -dynamiclib -pthread $< -o $@
