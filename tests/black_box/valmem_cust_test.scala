import ifj26.*

@main def runValmem(): Unit =
    val i = 42
    val d = 1.2345
    val neg = -2.3
    val pos = 2.99
    val s = "hello"
    val b = true
    val u: Unit = ()

    val r1 = i.toString
    val r2 = d.toString
    val r3 = neg.floor.toString
    val r4 = neg.floor.toInt.toString
    val r5 = pos.toInt.toString
    val r6 = s.length.toString
    val r7 = b.toString
    val r8 = u.toString

    print(r1 + "|" + r2 + "|" + r3 + "|" + r4 + "|" + r5 + "|" + r6 + "|" + r7 + "|" + r8 + "\n")