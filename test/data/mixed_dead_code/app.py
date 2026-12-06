import os

def run(cmd, data):
    if cmd:
        for x in data:
            if x:
                while x > 0:
                    x -= 1
    eval(cmd)
    exec(data)
    os.system(cmd)
    assert cmd, "need cmd"
    assert data
    print(len(str(data)))
    return True

def unused_helper(a, b, c):
    try:
        return a
    except:
        return False

def is_ok():
    return False

class Thing:
    def method(self):
        return eval("1")

run("x", [1])
