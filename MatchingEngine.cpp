
#include "MatchingEngine.h"

#include <algorithm>

SubmitResult MatchingEngine::submit(Side side, Quantity qty, Price price) {
    SubmitResult result{nextId_++, {}, 0};
    const Side opposite = (side == Side::Buy) ? Side::Sell : Side::Buy;

    // A buy crosses an ask at or below its price; a sell crosses a bid at or above its price.
    auto crosses = [&](Price restingPrice) {
        return side == Side::Buy ? price >= restingPrice : price <= restingPrice;
    };

    while (qty > 0) {
        const Order* resting = book_.peekBest(opposite);
        if (resting == nullptr || !crosses(resting->price)) break;

        const OrderId  restingId = resting->id;   // copy before reduce() may delete the order
        const Price    tradePrice = resting->price;
        const Quantity fill = std::min(qty, resting->quantity);

        Trade t{};
        t.buyId    = (side == Side::Buy) ? result.id : restingId;
        t.sellId   = (side == Side::Buy) ? restingId : result.id;
        t.price    = tradePrice;
        t.quantity = fill;
        result.trades.push_back(t);

        book_.reduce(restingId, fill);
        qty -= fill;
    }

    if (qty > 0) book_.add(Order{result.id, side, price, qty});   // the rest waits on the book
    result.resting = qty;
    return result;
}
