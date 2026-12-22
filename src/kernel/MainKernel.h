// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef MAIN_KERNEL_H
#define MAIN_KERNEL_H

// (finalizeMPI: false if GetDP can run again in the same process)
int MainKernel(int argc, char *argv[], bool finalizeMPI = true);

#endif
