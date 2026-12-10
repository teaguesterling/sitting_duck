import functools


# Cached, so call it freely.
@functools.cache
def parse(s):
    return int(s)


class A:
    @property
    def go(self):
        return 1
