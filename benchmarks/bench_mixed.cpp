// Fixed command cycles keep book size stable while exercising partial fills.
// Inputs and sample storage are prepared before timing. This measures one
// thread in-process, not network latency or independently paced throughput.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "engine/book/order_book.hpp"

using namespace mercury;
using Clock = std::chrono::steady_clock;

namespace {
enum class Kind { RestBuy, RestSell, CrossBuy, CancelSell, MarketSell, CancelBuy };
constexpr const char* names[] = {
    "rest_buy", "rest_sell", "cross_buy", "cancel_sell", "market_sell", "cancel_buy"};
struct Command { Kind kind; Price price; OrderId id; };
struct Sample { Kind kind; double ns; };

std::vector<Command> tape(std::size_t cycles) {
    std::vector<Command> commands;
    commands.reserve(cycles * 6);
    for (std::size_t i = 0; i < cycles; ++i) {
        const auto bid = static_cast<OrderId>(1001 + i * 3);
        const auto ask = bid + 1;
        const Price offset = static_cast<Price>(i % 10);
        commands.push_back({Kind::RestBuy, 9990 - offset, bid});
        commands.push_back({Kind::RestSell, 10010 + offset, ask});
        commands.push_back({Kind::CrossBuy, 10010 + offset, bid + 2});
        commands.push_back({Kind::CancelSell, 0, ask});
        commands.push_back({Kind::MarketSell, 0, 0});
        commands.push_back({Kind::CancelBuy, 0, bid});
    }
    return commands;
}

Quantity apply(OrderBook& book, const Command& command) {
    switch (command.kind) {
    case Kind::RestBuy:
        return book.submit_limit(Side::Buy, command.price, 10, 0, command.id).resting;
    case Kind::RestSell:
        return book.submit_limit(Side::Sell, command.price, 10, 0, command.id).resting;
    case Kind::CrossBuy:
        return book.submit_limit(Side::Buy, command.price, 4, 0, command.id).filled;
    case Kind::MarketSell:
        return book.submit_market(Side::Sell, 5).filled;
    case Kind::CancelSell:
    case Kind::CancelBuy:
        return book.cancel(command.id) ? 1 : 0;
    }
    throw std::logic_error("Unknown command");
}

Quantity expected(Kind kind) {
    switch (kind) {
    case Kind::RestBuy:
    case Kind::RestSell: return 10;
    case Kind::CrossBuy: return 4;
    case Kind::MarketSell: return 5;
    default: return 1;
    }
}

void execute(OrderBook& book, const std::vector<Command>& commands, std::vector<Sample>* samples) {
    for (const auto& command : commands) {
        const auto start = Clock::now();
        const auto result = apply(book, command);
        const auto end = Clock::now();
        if (result != expected(command.kind)) throw std::runtime_error("Workload fill/cancel mismatch");
        if (samples) samples->push_back({command.kind,
            std::chrono::duration<double, std::nano>(end - start).count()});
    }
    book.check_invariants();
    if (book.resting_order_count() != 1000 || book.total_quantity(Side::Buy) != 50000 ||
        book.total_quantity(Side::Sell) != 50000) throw std::runtime_error("Workload changed baseline depth");
}

double percentile(const std::vector<double>& sorted, double p) {
    const auto rank = static_cast<std::size_t>(std::ceil(p * static_cast<double>(sorted.size())));
    return sorted[rank - 1];
}
}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 4) throw std::invalid_argument("Usage: bench_mixed samples.csv cycles warmup_cycles");
        const auto parse = [](const char* value) {
            const std::string input(value);
            if (input.empty() || input.find_first_not_of("0123456789") != std::string::npos)
                throw std::invalid_argument("Cycle counts must be decimal integers");
            const auto count = std::stoull(input);
            if (count < 1 || count > 1000000) throw std::invalid_argument("Cycle counts must be 1–1000000");
            return static_cast<std::size_t>(count);
        };
        const auto cycles = parse(argv[2]);
        const auto warmups = parse(argv[3]);
        const auto warmup = tape(warmups);
        const auto measured = tape(cycles);
        std::vector<Sample> samples;
        samples.reserve(measured.size());
        OrderBook book;
        for (OrderId id = 1; id <= 1000; ++id) {
            const bool buy = id % 2 == 0;
            book.submit_limit(buy ? Side::Buy : Side::Sell,
                buy ? 9000 - static_cast<Price>(id % 50) : 11000 + static_cast<Price>(id % 50),
                100, 0, id);
        }
        execute(book, warmup, nullptr);
        execute(book, measured, &samples);
        // Serialization and summaries are deliberately outside the timed path.
        std::ofstream raw(argv[1]);
        raw.exceptions(std::ios::failbit | std::ios::badbit);
        raw << "sample,operation,latency_ns\n";
        for (std::size_t i = 0; i < samples.size(); ++i)
            raw << i << ',' << names[static_cast<std::size_t>(samples[i].kind)] << ',' << samples[i].ns << '\n';
        raw.close();
        std::cout << "operation,count,p50_ns,p95_ns,p99_ns,max_ns\n";
        for (std::size_t kind = 0; kind < 6; ++kind) {
            std::vector<double> values;
            values.reserve(cycles);
            for (const auto& sample : samples)
                if (static_cast<std::size_t>(sample.kind) == kind) values.push_back(sample.ns);
            std::sort(values.begin(), values.end());
            std::cout << names[kind] << ',' << values.size() << ',' << percentile(values, .50) << ','
                << percentile(values, .95) << ',' << percentile(values, .99) << ',' << values.back() << '\n';
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
