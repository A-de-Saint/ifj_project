import ifj26.*

@main def runBuiltins(): Unit =
    val line = readLine()
    val len = strLength(line)
    val clean = subStr(line, 0, len - 1)
    val a = readInt()
    val b = readInt()
    val d = readDouble()

    print(clean + " | len=" + toStr(strLength(clean)) + "\n")
    print(toStr(a) + "," + toStr(b) + "," + toStr(d) + "," + toStr(toInt(d)) + "\n")

    val sub = subStr(clean, 6, 9)
    val c0 = ord(clean, 0)
    val cEmpty = ord("", 0)
    val ch = chr(65)
    print(sub + ":" + toStr(c0) + ":" + toStr(cEmpty) + ":" + ch + "\n")

    val u: Unit = ()
    print(u)
    print("\n")