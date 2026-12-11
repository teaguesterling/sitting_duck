def f():
    global z
    def g():
        pass

def o():
    y = 1

    def p():
        nonlocal y
        def q():
            pass
