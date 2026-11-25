import ifj26.*

case class Acc(total: Double, count: Int)

extension (acc: Acc)
    def addVal(v: Double): Acc = Acc(acc.total + v, acc.count + 1)
    def avg: Double | Unit =
        if acc.count == 0 then
            ()
        else
            acc.total / acc.count

@main def runIntegration(): Unit =
    val n = readInt()
    var acc = Acc(0.0, 0)

    for
        i <- 1 to n
        if i > 0
    do
        val maybeNum = readDoubleMaybe()
        acc = maybeNum match
            case d: Double => acc.addVal(d)
            case x: Unit => acc
            case _ => acc

    val report = acc.avg match
        case u: Unit => "no-data"
        case m: Double => s"count=${acc.count} sum=${acc.total} avg=$m floor=${m.floor.toInt}"
        case _ => "err"

    print(report + "\n")