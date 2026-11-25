import ifj26.*

def traceBound(label: String, v: Int): Int =
    print("(" + label + ")")
    v

@main def runForLoops(): Unit =
    for i <- traceBound("s", readInt()) to traceBound("e", readInt()) by traceBound("st", readInt()) do
        print(" " + toStr(i))
    print("\n")

    for j <- 5 to 1 by -2 do print(toStr(j) + ",")
    print("\n")

    for k <- 5 to 1 do
        print("empty")

    for
        m <- 0 until 10
        if (m / 2) * 2 == m
        if m > 2 && m < 9
    do
        print(toStr(m) + " ")
    print("\n")