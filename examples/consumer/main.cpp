#include <engine/book/order_book.hpp>
#include <iostream>

int main() {
    using mercury::Side;
    mercury::OrderBook book;

    // Two sellers queue at the same price. The buyer reaches both.
    book.submit_limit(Side::Sell, 101, 40, 1, 11);
    book.submit_limit(Side::Sell, 101, 60, 2, 12);
    const auto buy = book.submit_market(Side::Buy, 55, 3, 13);
    book.check_invariants();

    for (const auto& trade : buy.trades) {
        std::cout << "order " << trade.passive << " sold " << trade.quantity
                  << " at " << trade.price << '\n';
    }

    if (buy.trades.size() != 2 || buy.trades[0].passive != 11 ||
        buy.trades[0].quantity != 40 || buy.trades[1].passive != 12 ||
        buy.trades[1].quantity != 15 || book.quantity_at(Side::Sell, 101) != 45) {
        std::cerr << "Unexpected fill order or remaining quantity\n";
        return 1;
    }
}
