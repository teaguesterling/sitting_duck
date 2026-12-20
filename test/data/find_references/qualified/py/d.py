class Box:
    def f(self):
        return 1


def use_local():
    obj = Box()
    return obj.f()
