/***************************************************************************
 *   ICORP.H   - main include file for Corridor 8                          *
 *                                                                         *
 *                                                     02/27/96  Les Bird  *
 ***************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <setjmp.h>
#include <fcntl.h>
#include <ctype.h>
#include <sys/types.h>
#include <sys/stat.h>

//** BUILD includes
#include "build.h"
#include "baselayer.h"
#include "cache1d.h"
#include "pragmas.h"
#include "mmulti.h"
#include <unistd.h>
#include "names.h"
#include "pragmas.h"

//** SOS includes
#include "sos.h"
#include "sosm.h"
#include "profile.h"
#if 0
#include "sosez.h"
#endif

//** SCITECH PMODE.LIB includes
// #include "pmpro.h"  /* not in the port */

//** Corridor 8 includes
#include "corr8.h"
#include "c8port.h"
#include "c8design.h"   /* the design packet features (2026-12-14) */

#ifdef MISTER_HYBRID
// MiSTer: the game leaves on the engine's quit event: another core was loaded, or SIGTERM (patch_c8exit.py, 2026-12-23)
int mister_handleevents(void);
#define handleevents mister_handleevents
#endif
