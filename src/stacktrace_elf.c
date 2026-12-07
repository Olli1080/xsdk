#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>

#include "xsdk/kernel.h"

// std::stacktrace's names, files and lines for a title built with XSDK_STACKTRACE=elf (docs/scope/79-cpp-library.md,
// step 6). libstdc++ hands an address to libbacktrace, which looks for the running executable at "/proc/self/exe" and
// reads its DWARF. A console title has no such file, so path.c asks this function where the title's own ELF is: beside
// the .xex, named for it, which the build puts there. Nothing in the library refers to it, so only a title that links it
// by name (-Wl,-u,xsdk_stacktrace_elf_path) takes it, and others keep an empty description().

// The path of the running title's ELF into buffer: the .xex's own path with .elf for its extension. false if the title
// has no .xex path or it doesn't fit.
bool xsdk_stacktrace_elf_path(char *buffer, size_t size)
{
	const char *const image = ExLoadedImageName;
	if (!image)
		return false;
	const size_t length = strlen(image);
	static const char XEX[] = ".xex";
	static const char ELF[] = ".elf";
	const size_t extension = sizeof(XEX) - 1;
	if (length < extension || strcasecmp(image + length - extension, XEX) != 0 || length >= size)
		return false;
	memcpy(buffer, image, length - extension);
	memcpy(buffer + length - extension, ELF, sizeof(ELF));
	return true;
}
