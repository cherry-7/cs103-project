
#include "MatchingEngine.h"
#include "OrderBook.h"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr Price       kTicksPerUnit = 100;   // 2 decimal places
constexpr std::size_t kDecimals     = 2;
constexpr std::size_t kBookLevels   = 5;

bool allDigits(const std::string& s) {
    return std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
}

Price parsePrice(const std::string& text) {
    const std::size_t dot = text.find('.');
    std::string whole = text.substr(0, dot);
    std::string frac  = (dot == std::string::npos) ? "" : text.substr(dot + 1);

    if ((whole.empty() && frac.empty()) || !allDigits(whole) || !allDigits(frac))
        throw std::invalid_argument("'" + text + "' is not a valid price");
    if (frac.size() > kDecimals)
        throw std::invalid_argument("price can have at most 2 decimal places");
    if (whole.size() > 12)
        throw std::invalid_argument("price is too large");

    frac.append(kDecimals - frac.size(), '0');   // "5" -> "50"
    const Price ticks = std::stoll(whole.empty() ? "0" : whole) * kTicksPerUnit + std::stoll(frac);
    if (ticks <= 0) throw std::invalid_argument("price must be greater than 0");
    return ticks;
}

Quantity parseQuantity(const std::string& text) {
    if (text.empty() || !allDigits(text))
        throw std::invalid_argument("'" + text + "' is not a whole number");
    if (text.size() > 12) throw std::invalid_argument("quantity is too large");
    const Quantity qty = std::stoll(text);
    if (qty <= 0) throw std::invalid_argument("quantity must be greater than 0");
    return qty;
}

OrderId parseOrderId(const std::string& text) {
    if (text.empty() || !allDigits(text) || text.size() > 18)
        throw std::invalid_argument("'" + text + "' is not a valid order id");
    return std::stoull(text);
}

// ---------- formatting ----------

std::string formatPrice(Price ticks) {
    std::ostringstream out;
    out << ticks / kTicksPerUnit << '.' << std::setw(kDecimals) << std::setfill('0')
        << ticks % kTicksPerUnit;
    return out.str();
}

std::string toUpper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

void printTrade(const Trade& t) {
    std::cout << "TRADE  " << t.quantity << " @ " << formatPrice(t.price)
              << "  (buy #" << t.buyId << ", sell #" << t.sellId << ")\n";
}

// ---------- commands ----------

void handleOrder(MatchingEngine& engine, Side side, std::vector<std::string> args,
                 std::vector<Trade>& tradeLog) {
    const std::string name = (side == Side::Buy) ? "BUY" : "SELL";
    args.erase(std::remove(args.begin(), args.end(), "@"), args.end());   // "@" is optional
    if (args.size() != 2) throw std::invalid_argument("usage: " + name + " <qty> @ <price>");

    const Quantity qty   = parseQuantity(args[0]);
    const Price    price = parsePrice(args[1]);

    const SubmitResult result = engine.submit(side, qty, price);
    for (const Trade& t : result.trades) {
        printTrade(t);
        tradeLog.push_back(t);
    }

    const Quantity filled = qty - result.resting;
    std::cout << "Order #" << result.id << " " << name << " " << qty << " @ " << formatPrice(price)
              << ": ";
    if (result.resting == 0)   std::cout << "fully filled\n";
    else if (filled == 0)      std::cout << "resting " << result.resting << "\n";
    else                       std::cout << "filled " << filled << ", resting " << result.resting << "\n";
}

void handleCancel(MatchingEngine& engine, const std::vector<std::string>& args) {
    if (args.size() != 1) throw std::invalid_argument("usage: CANCEL <order id>");
    const OrderId id = parseOrderId(args[0]);
    if (engine.cancel(id)) std::cout << "Order #" << id << " cancelled\n";
    else                   std::cout << "Order #" << id << " not found (already filled or cancelled?)\n";
}

// Ladder view: asks on top (highest first), then the spread, then bids (highest first).
void handleBook(const OrderBook& book) {
    const auto asks = book.depth(Side::Sell, kBookLevels);   // lowest first
    const auto bids = book.depth(Side::Buy, kBookLevels);    // highest first
    if (asks.empty() && bids.empty()) {
        std::cout << "(book is empty)\n";
        return;
    }

    std::cout << "        PRICE       QTY\n";
    for (auto it = asks.rbegin(); it != asks.rend(); ++it)
        std::cout << "ASK  " << std::setw(8) << formatPrice(it->price) << std::setw(10) << it->quantity << "\n";

    if (!asks.empty() && !bids.empty())
        std::cout << "---- spread " << formatPrice(asks.front().price - bids.front().price) << " ----\n";
    else
        std::cout << "--------------------\n";

    for (const LevelInfo& level : bids)
        std::cout << "BID  " << std::setw(8) << formatPrice(level.price) << std::setw(10) << level.quantity << "\n";
}

void handleTrades(const std::vector<Trade>& tradeLog) {
    if (tradeLog.empty()) {
        std::cout << "(no trades yet)\n";
        return;
    }
    for (const Trade& t : tradeLog) printTrade(t);
}

void printHelp() {
    std::cout << "Commands (not case-sensitive):\n"
                 "  BUY <qty> @ <price>    place a limit buy,  e.g. BUY 100 @ 10.50\n"
                 "  SELL <qty> @ <price>   place a limit sell, e.g. SELL 50 @ 10.55\n"
                 "  CANCEL <id>            cancel a resting order\n"
                 "  BOOK                   show the top " << kBookLevels << " price levels\n"
                 "  TRADES                 show all trades so far\n"
                 "  HELP                   show this list\n"
                 "  QUIT                   exit\n";
}

} 

int main() {
    OrderBook          book;
    MatchingEngine     engine(book);
    std::vector<Trade> tradeLog;

    std::cout << "Limit order matching system. Type HELP for commands.\n";
    std::string line;
    while (true) {
        std::cout << "> " << std::flush;
        if (!std::getline(std::cin, line)) break;   // Ctrl-D, or end of a piped file

        std::istringstream in(line);
        std::vector<std::string> words;
        for (std::string w; in >> w;) words.push_back(toUpper(w));
        if (words.empty()) continue;

        const std::string cmd = words[0];
        const std::vector<std::string> args(words.begin() + 1, words.end());

        try {
            if (cmd == "BUY")                         handleOrder(engine, Side::Buy, args, tradeLog);
            else if (cmd == "SELL")                   handleOrder(engine, Side::Sell, args, tradeLog);
            else if (cmd == "CANCEL")                 handleCancel(engine, args);
            else if (cmd == "BOOK")                   handleBook(book);
            else if (cmd == "TRADES")                 handleTrades(tradeLog);
            else if (cmd == "HELP")                   printHelp();
            else if (cmd == "QUIT" || cmd == "EXIT")  break;
            else std::cout << "Unknown command '" << cmd << "'. Type HELP for commands.\n";
        } catch (const std::invalid_argument& e) {
            std::cout << "Error: " << e.what() << "\n";
        }
    }
    std::cout << "\nBye.\n";
    return 0;
}
