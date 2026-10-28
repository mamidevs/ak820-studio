ENCODER_MAP_ENABLE = yes
APP_MENU_ENABLE = yes
DASHBOARD_BACKEND = qp
# Eager per-key debounce: a press is reported on the first contact instead of
# after DEBOUNCE ms of silence (the sym_defer_g default added a flat 5 ms to
# every press and release). Releases stay deferred, so chatter cannot double
# a key; the 5 ms window only locks out bounce after the edge.
DEBOUNCE_TYPE = asym_eager_defer_pk
