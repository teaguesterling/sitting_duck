X = 1


def f(a, b: int, c=2, mode: str = X, *args, flag: bool = False, **kw) -> None:
    pass


def g(*, k=1):
    pass


def h(a, /, b):
    pass
