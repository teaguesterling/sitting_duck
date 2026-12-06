# Fixture for #202: inputs that tell the attribute operators and the native
# pseudo-classes apart. Each function exists to make one wrong behaviour fail.
import pytest


# annotation holds "pytest" as a prefix
@pytest.fixture
def fixture_fn():
    return 1


# annotation holds "pytest" but does not start with it
@register("pytest")
def registered_fn():
    return 2


# signature is exactly int
def shallow_int(x) -> int:
    return x


# signature contains int but is not int
def ints_not_shallow(x) -> list[int]:
    return [x]


# signature is None: typed, and also void
def none_shallow() -> None:
    pass


# no signature: not typed, void
def untyped():
    pass
