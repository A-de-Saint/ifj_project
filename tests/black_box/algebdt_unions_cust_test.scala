import ifj26.*

type Num = Int | Double
type Value = Num | String | Unit

def classify(v: Value): String =
    v match
        case 0 => "zero"
        case n: Int if n > 0 => "posInt:" + toStr(n)
        case n: Int => "negInt:" + toStr(n)
        case d: Double => "dbl:" + toStr(d)
        case s: String => "str:" + s
        case _ => "unit"

@main def runUnions(): Unit =
    val v1 = readIntMaybe()
    val v2 = readIntMaybe()
    val v3 = readIntMaybe()
    val v4 = readDoubleMaybe()
    val v5 = readDoubleMaybe()

    print(classify(v1) + "\n")
    print(classify(v2) + "\n")
    print(classify(v3) + "\n")
    print(classify(v4) + "\n")
    print(classify(v5) + "\n")
    print(classify("hi") + "\n")