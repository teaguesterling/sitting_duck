@d
def a():
    pass
@d
def b():
    pass

class C:
    @property
    def x(self):
        return 1
    def y(self):
        return 2

@overload
def f(v: int): ...
@overload
def f(v: str): ...
def f(v):
    return v

@d
def g():
    pass
z = 2

@d
def h():
    pass
# about i
@d
def i():
    pass
