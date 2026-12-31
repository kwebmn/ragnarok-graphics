#include "core/my_shop.hpp"

namespace uagfx::myshop {

long long netEarned(long long gross, int taxPer10000) {
    double z = double(gross);
    z -= z * taxPer10000 / 10000.;
    return (long long)z;
}

std::string buyerOf(const std::string& line) {
    static const std::string tail = " has bought your item(s).";
    if (line.size() <= tail.size() || line.compare(line.size() - tail.size(), tail.size(), tail) != 0) return "";
    const std::string name = line.substr(0, line.size() - tail.size());
    return name.find_first_not_of(' ') == std::string::npos ? "" : name;
}

long long worth(const std::vector<Row>& rows) {
    long long t = 0;
    for (const Row& r : rows) t += r.price * r.left;
    return t;
}

void Ledger::stock(int index, const std::string& name, long long price) {
    Thing& t = things_[index];
    t.name = name;
    t.price = price;
}

void Ledger::zeny(long long total, uint64_t ms) {
    rise_ = lastZeny_ >= 0 && total > lastZeny_ ? total - lastZeny_ : 0;
    riseAt_ = ms;
    lastZeny_ = total;
}

bool Ledger::sold(int index, int amount, const std::string& time, Sale& out, uint64_t ms) {
    const auto it = things_.find(index);
    if (it == things_.end() || amount <= 0) return false;
    it->second.sold += amount;
    out = Sale{time, it->second.name, amount, it->second.price * amount};
    earned_ += out.zeny;
    if (rise_ > 0 && ms >= riseAt_ && ms - riseAt_ <= kPaidWithinMs) {  // the purchase's payment
        paid_ += rise_;
        covered_ += out.zeny;
        purchaseAt_ = riseAt_;
        purchase_ = true;
    } else if (purchase_ && ms >= purchaseAt_ && ms - purchaseAt_ <= kPaidWithinMs) {  // another place of it
        covered_ += out.zeny;
    }
    rise_ = 0;
    sales_.insert(sales_.begin(), out);
    if (sales_.size() > 50) sales_.pop_back();
    return true;
}

int Ledger::soldOf(int index) const {
    const auto it = things_.find(index);
    return it == things_.end() ? 0 : it->second.sold;
}

void Ledger::clear() {
    things_.clear();
    sales_.clear();
    earned_ = paid_ = covered_ = rise_ = 0;
    purchase_ = false;
}

}  // namespace uagfx::myshop
