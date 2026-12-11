#include <assert.h>
#include <stdbool.h>

#include "../../src/core/airyfirm_clean_lifecycle.h"

typedef struct {
    int calls;
    bool last;
} mock_osd_t;

static void apply(bool enabled, void *context) {
    mock_osd_t *mock = context;
    mock->calls++;
    mock->last = enabled;
}

int main(void) {
    airyfirm_clean_session_t session = {0};
    mock_osd_t mock = {0};
    assert(!airyfirm_clean_session_start(&session, false, apply, &mock));
    assert(!session.active && mock.calls == 0);
    assert(airyfirm_clean_session_start(&session, true, apply, &mock));
    assert(session.active && mock.calls == 1 && !mock.last);
    assert(!airyfirm_clean_session_start(&session, true, apply, &mock));
    assert(mock.calls == 1);
    /* Explicit stop restores the saved legacy preference once. */
    assert(airyfirm_clean_session_stop(&session, true, apply, &mock));
    assert(!session.active && mock.calls == 2 && mock.last);
    assert(!airyfirm_clean_session_stop(&session, true, apply, &mock));
    assert(mock.calls == 2);
    /* Status-error cleanup uses the same stop path, including legacy OSD No. */
    assert(airyfirm_clean_session_start(&session, true, apply, &mock));
    assert(airyfirm_clean_session_stop(&session, false, apply, &mock));
    assert(!session.active && mock.calls == 4 && !mock.last);
    assert(!airyfirm_clean_session_start(0, true, apply, &mock));
    assert(!airyfirm_clean_session_start(&session, true, 0, &mock));
    return 0;
}
