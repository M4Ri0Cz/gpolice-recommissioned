"""Drawing scale and pointer flags used by both window systems."""

SHIFT, CONTROL, ALT = 1, 4, 8
factor = 1.0


def size(value):
    return round(value * factor) if value >= 0 else value
