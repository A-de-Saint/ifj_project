import ifj26.*

case class Pair(a: Int, b: Int)

@main def runInterpolated(): Unit =
    val lang = "IFJ"
    val ver = 26
    val pi = 3.14159
    val p = Pair(4, 9)

    val single = s"$lang${ver + 1} cost=$$0 pi=$pi len=${lang.length} pt=(${p.a},${p.b}) \"ok\""
    val multi = s"""Line "1": $lang
Line "2": ${pi * 2}"""

    print(single + "\n")
    print(multi + "\n")