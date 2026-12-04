
#include "MatchingEngine.h"
#include "OrderBook.h"

#include <iostream>

static int failures = 0;
static int checks   = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++checks;                                                                \
        if (!(cond)) {                                                           \
            ++failures;                                                          \
            std::cout << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #cond "\n"; \
        }                                                                        \
    } while (0)

static Order buy(OrderId id, Price p, Quantity q)  { return {id, Side::Buy, p, q}; }
static Order sell(OrderId id, Price p, Quantity q) { return {id, Side::Sell, p, q}; }

static void emptyBook() {
    OrderBook b;
    CHECK(!b.bestBid().has_value());
    CHECK(!b.bestAsk().has_value());
    CHECK(b.peekBest(Side::Buy) == nullptr);
    CHECK(b.isEmpty(Side::Sell));
    CHECK(!b.cancel(1));
    CHECK(!b.reduce(1, 1));
}

static void pricePriority() {
    OrderBook b;
    b.add(buy(1, 1000, 10));
    b.add(buy(2, 1020, 10));
    b.add(buy(3, 1010, 10));
    CHECK(b.bestBid() == 1020);          // highest bid wins
    b.add(sell(4, 1050, 10));
    b.add(sell(5, 1030, 10));
    b.add(sell(6, 1040, 10));
    CHECK(b.bestAsk() == 1030);          // lowest ask wins
}

static void timePriority() {
    OrderBook b;
    b.add(buy(1, 1000, 10));
    b.add(buy(2, 1000, 10));
    CHECK(b.peekBest(Side::Buy)->id == 1);   // earlier order first at the same price
}

static void partialReduce() {
    OrderBook b;
    b.add(buy(1, 1000, 10));
    b.add(buy(2, 1000, 5));
    CHECK(b.reduce(1, 3));
    CHECK(b.peekBest(Side::Buy)->id == 1);       // still at the front
    CHECK(b.peekBest(Side::Buy)->quantity == 7);
    CHECK(b.depth(Side::Buy, 1)[0].quantity == 12);
}

static void fullReduceRemovesLevel() {
    OrderBook b;
    b.add(buy(1, 1000, 10));
    b.add(buy(2, 990, 10));
    CHECK(b.reduce(1, 10));
    CHECK(!b.contains(1));
    CHECK(b.bestBid() == 990);                   // the empty 10.00 level is gone
    CHECK(b.depth(Side::Buy, 5).size() == 1);
}

static void cancelFromMiddle() {
    OrderBook b;
    b.add(sell(1, 1000, 10));
    b.add(sell(2, 1000, 20));
    b.add(sell(3, 1000, 30));
    CHECK(b.cancel(2));
    CHECK(b.depth(Side::Sell, 1)[0].quantity == 40);
    CHECK(b.peekBest(Side::Sell)->id == 1);
    b.reduce(1, 10);
    CHECK(b.peekBest(Side::Sell)->id == 3);      // queue order kept around the gap
    CHECK(!b.cancel(2));                         // cannot cancel twice
}

static void rejectsBadInput() {
    OrderBook b;
    CHECK(b.add(buy(1, 1000, 10)));
    CHECK(!b.add(buy(1, 1000, 10)));             // duplicate id
    CHECK(!b.add(buy(2, 1000, 0)));              // zero quantity
    CHECK(!b.add(buy(3, 0, 10)));                // zero price
    CHECK(!b.reduce(1, 11));                     // more than is open
    CHECK(!b.reduce(1, 0));
    CHECK(b.size() == 1);
}

static void depthOrderAndLimit() {
    OrderBook b;
    for (OrderId i = 1; i <= 6; ++i) b.add(sell(i, 1000 + static_cast<Price>(i) * 10, 1));
    auto d = b.depth(Side::Sell, 3);
    CHECK(d.size() == 3);
    CHECK(d[0].price == 1010 && d[1].price == 1020 && d[2].price == 1030);
}

// ---- stand-in engine ----

static void engineSweepsLevels() {
    OrderBook b;
    MatchingEngine e(b);
    e.submit(Side::Sell, 30, 1010);              // #1
    e.submit(Side::Sell, 30, 1020);              // #2
    auto r = e.submit(Side::Buy, 50, 1020);      // #3 takes all of #1, 20 of #2
    CHECK(r.trades.size() == 2);
    CHECK(r.trades[0].price == 1010 && r.trades[0].quantity == 30);
    CHECK(r.trades[1].price == 1020 && r.trades[1].quantity == 20);
    CHECK(r.resting == 0);
    CHECK(b.peekBest(Side::Sell)->quantity == 10);
}

static void engineTradesAtRestingPrice() {
    OrderBook b;
    MatchingEngine e(b);
    e.submit(Side::Buy, 100, 1050);
    auto r = e.submit(Side::Sell, 30, 1045);
    CHECK(r.trades.size() == 1 && r.trades[0].price == 1050);
    CHECK(b.peekBest(Side::Buy)->quantity == 70);
}

static void engineRestsRemainder() {
    OrderBook b;
    MatchingEngine e(b);
    e.submit(Side::Sell, 10, 1000);
    auto r = e.submit(Side::Buy, 25, 1000);
    CHECK(r.resting == 15);
    CHECK(b.bestBid() == 1000 && b.isEmpty(Side::Sell));
    auto none = e.submit(Side::Sell, 5, 1100);   // does not cross
    CHECK(none.trades.empty() && none.resting == 5);
}

int main() {
    emptyBook();
    pricePriority();
    timePriority();
    partialReduce();
    fullReduceRemovesLevel();
    cancelFromMiddle();
    rejectsBadInput();
    depthOrderAndLimit();
    engineSweepsLevels();
    engineTradesAtRestingPrice();
    engineRestsRemainder();

    std::cout << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
