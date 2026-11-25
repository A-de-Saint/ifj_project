import ifj26.*

def sub(a: Int, b: Int): Int = a - b

def mul(a: Int, b: Int): Int = a * b

@main def runFunexp(): Unit =
    val r1 = sub(readInt(), readInt())
    val r2 = mul(readInt() + 1, sub(readInt(), 10))
    val r3 = strLength(subStr("abcdefgh", 1 + 1, 2 * 3)) + mul(2, 3)

    print(toStr(r1) + "\n")
    print(toStr(r2) + "\n")
    print(toStr(r3) + "\n")