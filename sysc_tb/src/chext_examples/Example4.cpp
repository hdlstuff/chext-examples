#include <Example4.hpp>

#include <chext_test/amba/axi4/full/ReadWriteTester.hpp>
#include <chext_test/amba/axi4/full/Transaction.hpp>
#include <chext_test/chext_test.hpp>
#include <chext_test/deadlock/deadlock.hpp>
#include <chext_test/util/Spawn.hpp>

#include <chext_test/amba/axi4/lite/hal.hpp>
#include <chext_test/util/hal.hpp>
#include <hdlstuff_hal/hal.hpp>

#include <jqr/core.hpp>
#include <jqr/dump.hpp>

#include <systemc>
#include <verilated_vcd_sc.h>

#include <algorithm>
#include <fstream>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <boost/endian.hpp>
#include <chext_test/amba/axi4/full/Transaction.hpp>

using namespace chext_test;
using namespace sc_core;
using namespace sc_dt;

struct Testbench : public chext_test::TestBenchBase {
    Testbench(sc_module_name const& name = "testbench")
        : TestBenchBase { name }
        , SC_NAMED(dut)
        , SC_NAMED(clock, sc_time(2, SC_NS))
        , SC_NAMED(reset)
    {

        dut.clock(clock);
        dut.reset(reset);
    }

    Example4 dut;

private:
    sc_clock clock;
    sc_signal<bool> reset;

    void entry() override {
        resetDut();

        sc_join j;

        auto sendString = [this](const std::string& s) {
            for (auto c : s) {
                dut.sourceTask.send({ .last = false, .data = (unsigned char)c });
            }
            dut.sourceTask.send({ .last = true, .data = 0 });
        };

        auto readString = [this]() {
            std::string result;
            while (true) {
                auto x = dut.sinkResult.receive();
                if (x.last) {
                    break;
                }
                result.push_back((char)x.data);
            }
            return result;
        };

        fmt::println("No Deadlock Test");

        SC_SPAWN_TO(j) {
            sendString("ab");
            sendString("d");
            sendString("g");
            sendString("hi");
        };

        SC_SPAWN_TO(j) {
            for (int i = 0; i < 4; ++i) {
                auto result = readString();
                fmt::println("sink: '{}' @{}", result, sc_time_stamp().to_string());
            }
        };

        j.wait();

        fmt::println("Deadlock Test");
        SC_SPAWN_TO(j) {
            sendString("abasdfasdf");
            sendString("d");
            sendString("g");
            sendString("hi");
        };

        SC_SPAWN_TO(j) {
            for (int i = 0; i < 4; ++i) {
                auto result = readString();
                fmt::println("sink: '{}' @{}", result, sc_time_stamp().to_string());
            }
        };

        j.wait();

        finish();
    }

    void resetDut() {
        wait(clock.negedge_event());
        reset.write(true);

        wait(clock.negedge_event());
        wait(clock.negedge_event());

        reset.write(false);

        wait(clock.negedge_event());
    }
};
int sc_main(int argc, char** argv) {
    chext_test::deadlock::enable(); // before the DUT is constructed
    Verilated::commandArgs(argc, argv);
    Verilated::traceEverOn(true);

    Testbench tb;
    chext_test::deadlock::registerModule(tb.dut.getVerilatedModule(), MODULE_GRAPH);
    sc_start(SC_ZERO_TIME);

    std::unique_ptr<VerilatedVcdSc> trace_file = std::make_unique<VerilatedVcdSc>();
    tb.dut.traceVerilated(trace_file.get(), 99);
    trace_file->open("MyTestBench.vcd");

    sc_start(sc_time(1, SC_US));
    chext_test::deadlock::check(tb.dut.getVerilatedModule()); // prints any cycles
    trace_file->close();

    chext_test::deadlock::unregisterModule(tb.dut.getVerilatedModule());
    return 0;
}