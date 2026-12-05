# a comment
import os

LIMIT = 10


def greet(name: str, times=2):
    """Say hello."""
    total = times
    for i in range(total):
        print(f"hi {name}", i)
    return None


class Greeter:
    pass
