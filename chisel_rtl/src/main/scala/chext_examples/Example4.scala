package chext_examples

import chisel3._
import chisel3.experimental.prefix

import chext.{elastic => e}
import e.ConnectOp._

import chext.amba.axi4
import axi4.Ops._

import chext.{ldstr => ldst}
import chext.stream

class Example4_Data extends Bundle {
  val data = UInt(64.W)
  val last = Bool()
}

case class Example4_Config() {
  val genTask = new Example4_Data
  val genResult = new Example4_Data
}
/**
  * A simple example of deadlock checking
  * Input is a stream of data that is AAABBBAABB...
  * The module will try to reverse the order of the A's and B's
  * However, the module is designed to deadlock when the buffering
  * is not enough to hold all A's or B's. Last bit determines when the stream is finished.
  *
  */
class Example4_Basic(cfg: Example4_Config) extends Module {
  import cfg._

  val sourceTask = IO(e.Source(genTask))
  val sinkResult = IO(e.Sink(genResult))

  val wireSel = e.EWire(UInt(1.W))
  val wireA = e.EWire(genTask)
  val wireB = e.EWire(genResult)

  val fork0 = new e.Fork(sourceTask) {
    val transducer = new e.Transducer(fork(), wireSel) {
      val select = RegInit(0.U(1.W))
      val first = RegInit(true.B)
      out := select
      packet {
        when(first) {
          accept {
            first := in.last
            when(in.last) { select := ~select }
          }
        }.otherwise {
          consume {
            first := in.last
            when(in.last) { select := ~select }
          }
        }
      }
    }
    val inputFork = fork()

    val selectFork = new e.Fork(wireSel) {
      val demux = new e.Demux(
        inputFork,
        Seq(e.SinkBuffer(wireA, count = 5), e.SinkBuffer(wireB, count = 5)),
        e.SourceBuffer(fork(), count = 2)
      ) {
        last { in => in.last }
      }

      val mux = new e.Mux(
        Seq(wireB, wireA),
        sinkResult,
        e.SourceBuffer(fork(), count = 2)
      ) {
        last { in => in.last }
      }
    }
  }
}

class Example4(cfg: Example4_Config) extends Module with chext.TestBenchTop {
  import cfg._

  val sourceTask = IO(e.Source(genTask))
  val sinkResult = IO(e.Sink(genResult))

  val dut = Module(new Example4_Basic(cfg))
  sourceTask :=> dut.sourceTask
  dut.sinkResult :=> sinkResult

  declareClock(clock)
  declareReset(reset)
  declareElasticInterface(sourceTask, "Task")
  declareElasticInterface(sinkResult, "Result")
}

object Example4_Tb extends chext.TestBench {
  chext.deadlock.Monitor.enable(true)
  emit(new Example4(Example4_Config()))
}

object Example4_Emit extends App {
  emitVerilog(new Example4(Example4_Config()))
}
