#include <risk_engine.hpp>

#include <cstdlib>   // std::abs

SignedSize calc_cash_required(SignedSize current_shares, SignedSize new_shares, Price price, Size size) {
    Size cash_required = 0;

    if ((current_shares  > 0 && new_shares < 0) || (current_shares  < 0 && new_shares > 0)) {
        // cash is only required for the portion that goes past 0
        Size pure_new_position_size = static_cast<Size>(std::abs(new_shares));
        cash_required = pure_new_position_size * price;
    }
    else {
        // if it doesn't cross zero, check if the position magnitude is expanding
        Size current_abs = static_cast<Size>(std::abs(current_shares));
        Size new_abs = static_cast<Size>(std::abs(new_shares));

        if (new_abs > current_abs) {
            cash_required = size * price;
        } else {
            cash_required = 0;
        }
    }

    return static_cast<SignedSize>(cash_required);
}

void RiskEngine::add_user(UserId user_id, Size initial_balance) {
    // add a new user with initial cash balance
    UserInfo user_info{user_id, initial_balance, 0, {}};
    user_info_map_.emplace(user_id, std::move(user_info));
}

void RiskEngine::bookkeeping(const UserOrderMsg& order_msg) {

    switch (order_msg.status) {
        case OrderStatus::OPEN : {
            // reserve the full order against available, and record the resting order
            auto it = user_info_map_.find(order_msg.user_id);
            if (it == user_info_map_.end()) {
                return;
            }
            UserInfo& user = it->second;
            // reserve against the original size: the whole order's cash is set aside at placement
            Size order_notional = order_msg.original_size * order_msg.price;
            user.available_balance -= order_notional;
            user.reserved_balance += order_notional;

            // track the resting order so fills can decrement it and a later cancel can release the remainder
            UserSymbolInfo& info = user.symbol_info[order_msg.instrument_id];
            info.open_orders[order_msg.order_id] = order_msg;
            break;
        }
        case OrderStatus::CANCELED : {
            // release only what's still reserved for this order and drop it from the map
            auto it = user_info_map_.find(order_msg.user_id);
            if (it == user_info_map_.end()) {
                return;
            }
            UserInfo& user = it->second;
            // release against the resting size: fills already drew reserved down by the filled
            // portion, so the leftover reservation is exactly resting_size * price. releasing the
            // original size here would double-release on a cancel after a partial fill.
            Size order_notional = order_msg.resting_size * order_msg.price;
            user.available_balance += order_notional;
            user.reserved_balance -= order_notional;

            auto it2 = user.symbol_info.find(order_msg.instrument_id);
            if (it2 != user.symbol_info.end()) {
                it2->second.open_orders.erase(order_msg.order_id);
            }
            break;
        }
        default : {}
    }
}

void RiskEngine::bookkeeping(const UserFillMsg& fill_msg) {
    auto it = user_info_map_.find(fill_msg.user_id);
    if (it == user_info_map_.end()) {
        return;
    }
    UserInfo& user = it->second;
    Size notional = fill_msg.size * fill_msg.price;
    

    auto it2 = user.symbol_info.find(fill_msg.instrument_id);
    if (it2 == user.symbol_info.end()) {
        // no position / orders for this symbol yet
        // create new position with fill info
        SignedSize net_pos = fill_msg.is_long ? static_cast<SignedSize>(notional) 
                                            : -static_cast<SignedSize>(notional);
        user.symbol_info.emplace(fill_msg.instrument_id, UserSymbolInfo{net_pos, {}});
        user.cash_balance -= notional;
        user.available_balance -= notional;
    } else {
        UserSymbolInfo& info = it2->second;
        SignedSize signed_notional = fill_msg.is_long ? static_cast<SignedSize>(notional) 
                                                     : -static_cast<SignedSize>(notional);

        SignedSize new_shares = info.net_position + signed_notional;

        SignedSize cash_required = calc_cash_required(info.net_position, new_shares, fill_msg.price, fill_msg.size);

        user.cash_balance -= cash_required;

        info.net_position += signed_notional;
        
        // find order in map, if found, decrement size by fill size, if 0 after fill remove
        auto it3 = info.open_orders.find(fill_msg.order_id);
        if (it3 == info.open_orders.end()) {
            user.available_balance -= cash_required;
            return;
        } else {
            UserOrderMsg& open_order = it3 -> second;
            open_order.resting_size -= fill_msg.size;
            user.reserved_balance -= cash_required;
            if (open_order.resting_size == 0) {
                info.open_orders.erase(fill_msg.order_id);
            }
        }
    }
}

OrderRiskCheckResult RiskEngine::check_order_request(const PlaceOrderRequest& request) {
    auto it = user_info_map_.find(request.user_id);
    if (it == user_info_map_.end()) {
        return {false, OrderErrorCode::USER_NOT_FOUND};
    }
    UserInfo& user = it->second;

    Size order_notional = request.size * request.price;
    SignedSize order_shares = request.is_long ? static_cast<SignedSize>(request.size)
                                            : -static_cast<SignedSize>(request.size);

    SignedSize current_shares = 0;
    auto it2 = user.symbol_info.find(request.instrument_id);
    if (it2 != user.symbol_info.end()) {
        current_shares = it2->second.net_position;
    }

    SignedSize new_shares = current_shares + order_shares;

    Size cash_required = calc_cash_required(current_shares, new_shares, request.price, request.size);

    if (user.available_balance >= cash_required) {
        return {true, OrderErrorCode::NONE};
    } else {
        return {false, OrderErrorCode::INSUFFICIENT_BALANCE};
    }
}
