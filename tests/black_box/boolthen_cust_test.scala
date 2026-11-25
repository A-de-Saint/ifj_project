import ifj26.*

def traceBool(tag: String, result: Boolean): Boolean =
    print("[eval:" + tag + "]")
    result

def classifySign(n: Int): Unit =
    if n < 0 then
        print("neg\n")
    else if n == 0 then
        print("zero\n")
    else
        print("pos\n")

@main def runBoolthen(): Unit =
    val b1 = readBoolean()
    val b2 = readBoolean()

    val sc1 = b2 && traceBool("A", true)
    val sc2 = b1 || traceBool("B", false)
    val sc3 = b1 && traceBool("C", false)
    val sc4 = !b2 && (b1 != b2)

    print(sc1)
    print(" " + toStr(sc2) + " " + toStr(sc3) + " " + toStr(sc4) + "\n")

    classifySign(-5)
    classifySign(0)
    classifySign(7)

    if b1 then
        print("no-else-ok\n")
    if b2 then
        print("should-not-print\n")