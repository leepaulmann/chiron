// The start-up probe (startprobe.c): recorders around WinMain's callees, for scenes to compare its work between the modes.
#pragma once

#include "../loader/pe.h"

void startprobe_imports(struct pe_image *exe);  // before hooks_apply (the import slots)
void startprobe_install(struct pe_image *exe);  // after hooks_apply (the entries)
int scene_start_probe(int a, int b, int c, int d);
