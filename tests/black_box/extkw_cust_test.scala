import ifj26.*

case class Vec2(x: Int, y: Int)

@main def runExtkw(): Unit =
    val a = 6
    print(toStr(a.twice) + "\n")
    print(a.tag() + "\n")
    print(toStr(a.addMul(2, 5)) + "\n")

    val v = Vec2(3, -4)
    print(toStr(v.manhattan) + "\n")
    print(toStr(v.scale(3).manhattan) + "\n")

    val u1: Int | String = 15
    val u2: Int | String = "abc"
    print(u1.describe + " | " + u2.describe + "\n")

    val chained = (3.7).toInt.twice
    print(toStr(chained) + "\n")

extension (value: Int)
    def twice: Int = value * 2
    def tag(): String = "int:" + value.toString
    def addMul(other: Int, factor: Int): Int = (value + other) * factor

extension (v: Vec2)
    def manhattan: Int =
        val ax = if v.x < 0 then 0 - v.x else v.x
        val ay = if v.y < 0 then 0 - v.y else v.y
        ax + ay
    def scale(k: Int): Vec2 = Vec2(v.x * k, v.y * k)

extension (u: Int | String)
    def describe: String =
        u match
            case n: Int => "num=" + n.toString
            case s: String => "str=" + s
            case _ => "?"