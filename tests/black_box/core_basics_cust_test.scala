import ifj26.*

def isEven(n: Int): Int =
    if n == 0 then
        return 1
    else
        return isOdd(n - 1)

def isOdd(n: Int): Int =
    if n == 0 then
        return 0
    else
        return isEven(n - 1)

def sumUntilLimit(
    limit: Int,
 ): Int =
    var acc = 0
    var i = 1
    while i <= 100 do
        acc = acc + i
        if acc > limit then
            return acc
        else
            ()
        i = i + 1
    acc

@main def runCore(): Unit =
    /* outer block comment
       /* nested block comment */
    */
    val ml = """line1\n
line2"""
    print(ml)
    print("\n")

    var x = 10
    if x > 5 then
        val x = 99
        print(x)
        print(" ")
    else
        ()
    print(x)
    print("\n")

    val divNeg1 = -7 / 2
    val divNeg2 = 7 / -2
    print(divNeg1)
    print(" ")
    print(divNeg2)
    print("\n")

    val ev = isEven(6)
    val od = isOdd(6)
    val lim = sumUntilLimit(10)
    print(ev)
    print(" ")
    print(od)
    print(" ")
    print(lim)
    print("\n")