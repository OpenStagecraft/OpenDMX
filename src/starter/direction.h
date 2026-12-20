#ifndef ODN_STARTER_DIRECTION_H
#define ODN_STARTER_DIRECTION_H
#include <stdbool.h>
#include "port_config.h"

enum odn_direction_mode { ODN_DIRECTION_DISABLED, ODN_DIRECTION_INPUT, ODN_DIRECTION_OUTPUT };

/* Calls are serialized. stop must quiesce all routing and the physical driver;
 * it must be safe to retry after a partial start or failed stop. start must not
 * leave an active resource outside the corresponding stop's control. */
struct odn_direction_io {
    bool (*stop)(void *ctx, enum odn_direction_mode mode);
    bool (*start)(void *ctx, enum odn_direction_mode mode);
};
struct odn_direction {
    const struct odn_direction_io *io;
    void *ctx;
    enum odn_direction_mode current;
    bool cleanup_pending;
};

enum odn_direction_mode odn_direction_requested(const struct odn_port_config *config, bool switch_active);
bool odn_direction_init(struct odn_direction *, const struct odn_direction_io *, void *ctx);
/* Returns true only when the requested mode is reached. A failure leaves the
 * old or partially started mode marked for cleanup before any subsequent start. */
bool odn_direction_apply(struct odn_direction *, enum odn_direction_mode requested);
#endif
