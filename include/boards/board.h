#ifndef ODN_BOARD_H
#define ODN_BOARD_H

/* A build can select another compatible board profile with
 * -DODN_BOARD_HEADER='"boards/<profile>.h"'. A profile must provide the
 * hardware interface used by the current drivers and a unique BOARD_ID. */
#ifndef ODN_BOARD_HEADER
#error "Select a board profile through ODN_BOARD_HEADER"
#endif
#include ODN_BOARD_HEADER

#ifndef BOARD_DMX_PORT_COUNT
#error "Board profile must define BOARD_DMX_PORT_COUNT"
#endif
/* Persistence, management APIs and drivers still have two-port assumptions.
 * Fail closed until those components have been generalized and validated. */
#if BOARD_DMX_PORT_COUNT != 2
#error "Only two-port board profiles are supported by the current application"
#endif

#endif
