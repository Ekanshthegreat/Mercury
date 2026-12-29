// Each snapshot is a separate one-unit liquidity probe, not a historical fill.
#include "engine/book/order_book.hpp"

#include <algorithm>
#include <charconv>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
template <typename T>
T number(std::string_view field) {
    T value{};
    const auto end = field.data() + field.size();
    auto [ptr, error] = std::from_chars(field.data(), end, value);
    if (error != std::errc{} || ptr != end) throw std::invalid_argument("invalid integer");
    return value;
}

mercury::Price price(std::string_view field) {
    auto ticks = number<mercury::Price>(field);
    if (ticks <= 0 || ticks == mercury::kNoPrice) throw std::invalid_argument("invalid price");
    return ticks;
}

std::string_view take(std::string_view& row) {
    const auto tab = row.find('\t');
    if (tab == row.npos) throw std::invalid_argument("missing field");
    const auto field = row.substr(0, tab);
    row.remove_prefix(tab + 1);
    return field;
}

void replay(mercury::Price limit) {
    std::string line;
    if (!std::getline(std::cin, line) || line != "snapshot\tsymbol\texchange_time\tbid_ticks")
        throw std::invalid_argument("expected StrataDB snapshot header");
    std::uint64_t previous = 0;
    std::cout << "snapshot\tsymbol\tresult\tfill_ticks\n";
    while (std::getline(std::cin, line)) {
        std::string_view row(line);
        const auto sequence = number<std::uint64_t>(take(row));
        if (sequence <= previous) throw std::invalid_argument("out-of-order snapshot");
        previous = sequence;
        const auto symbol = take(row);
        if (symbol.empty() || !std::all_of(symbol.begin(), symbol.end(),
                [](char c) { return c >= 'A' && c <= 'Z'; }))
            throw std::invalid_argument("invalid symbol");
        number<std::uint64_t>(take(row));  // exchange time need not be monotone
        const auto bid = row == "NA" ? 0 : price(row);
        std::cout << sequence << '\t' << symbol << '\t';
        if (!bid) {
            std::cout << "no_bid\tNA\n";
            continue;
        }
        mercury::OrderBook book;
        book.submit_limit(mercury::Side::Buy, bid, 1, 1);
        const auto probe = book.submit_limit(mercury::Side::Sell, limit, 1, 2, 0, 0,
                                             mercury::TimeInForce::IOC);
        if (probe.filled) std::cout << "filled\t" << probe.last_trade_price << '\n';
        else std::cout << "below_limit\tNA\n";
    }
    if (std::cin.bad()) throw std::runtime_error("snapshot read failed");
}
}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::invalid_argument("usage: mercury_quote_replay SELL_LIMIT_TICKS");
        replay(price(argv[1]));
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
