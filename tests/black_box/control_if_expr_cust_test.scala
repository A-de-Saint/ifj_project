import ifj26.*

@main def runIfExpr(): Unit =
    val x = readInt()
    val y = readInt()

    val absX = if x < 0 then 0 - x else x
    val mixed1: Double = if x < 0 then 2.5 else 10
    val mixed2 = if y < 0 then 2.5 else 10

    val prod = x * y
    val clamped = if prod < -5 then
        -5
    else if prod > 5 then 5 else
        prod

    print(toStr(absX) + "\n")
    print(toStr(mixed1) + "\n")
    print(toStr(mixed2) + "\n")
    print(toStr(clamped) + "\n")