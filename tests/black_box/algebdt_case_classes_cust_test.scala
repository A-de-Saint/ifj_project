import ifj26.*

case class Point(x: Int, y: Int)
case class Circle(r: Double)

type Shape = Point | Circle

def describeShape(s: Shape): String =
    s match
        case Point(a, b) if a == 0 && b == 0 => "origin"
        case Point(a, b) => "point(" + toStr(a) + "," + toStr(b) + ")"
        case Circle(rad) => "circle(" + toStr(rad) + ")"
        case _ => "unknown"

@main def runCaseClasses(): Unit =
    val p0 = Point(0, 0)
    val p1 = Point(3, -4)
    val c1 = Circle(2.5)

    val distManhattan = p1.x + (0 - p1.y)
    print(toStr(distManhattan) + "\n")
    print(describeShape(p0) + "\n")
    print(describeShape(p1) + "\n")
    print(describeShape(c1) + "\n")