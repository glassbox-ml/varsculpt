import varsculpt

def test_suma_basica():
    assert varsculpt.suma(2, 3) == 5

def test_suma_negativos():
    assert varsculpt.suma(-10, 4) == -6

def test_suma_grandes():
    assert varsculpt.suma(2**40, 2**40) == (2**41)
