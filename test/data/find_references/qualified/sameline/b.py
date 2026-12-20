import a


class Box:
    def f(self, x):
        return x


def both(obj):
    return a.f(1) + obj.f(2)
