#pragma once

#include <cstdint>
#include <unordered_map>

#include <structs.hpp>

struct UserSymbolInfo {
    SignedSize net_position;
    std::unordered_map<OrderId, UserOrderMsg> open_orders;
};

struct UserInfo {
    UserId user_id;
    Size cash_balance; // cash balance in account
    Size reserved_balance; // balance reserved, e.g. for open orders
    Size available_balance;
    std::unordered_map<InstrumentId, UserSymbolInfo> symbol_info; // map of instrument_id to balance
};

struct OrderRiskCheckResult {
    bool success;
    OrderErrorCode error_code;
};

class RiskEngine {
    public:
        RiskEngine() = default;

        void add_user(UserId user_id, Size initial_balance);

        void bookkeeping(const UserOrderMsg& msg);

        void bookkeeping(const UserFillMsg& msg);

        // function to approve place orders
        OrderRiskCheckResult check_order_request(const PlaceOrderRequest& request);

    private:
        std::unordered_map<UserId, UserInfo> user_info_map_; // map of user_id to user info
};
