class C:
    def emit(self): pass
def a(): C().emit()
def b(): x().y().emit()
def c(): a.b().emit()
def d(): C.make().emit()
