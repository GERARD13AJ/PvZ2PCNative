// SPDX-License-Identifier: MIT
/*
 * GooglePlayPurchaseDriver compatibility hooks.
 *
 * This project has no Google Play Billing provider. Payment operations are
 * therefore unavailable. These hooks deliberately report that payments are
 * unsupported and never manufacture SKU catalogues, receipts, signatures,
 * purchase tokens, or validation callbacks.
 *
 * This is a safety boundary: local gameplay and resource modding must not
 * impersonate a payment provider or bypass the game's purchase verification.
 */

#include <pvz2native/dex/dex.h>

#include <cstdio>

namespace pvz2native {
namespace dex {
namespace {

constexpr const char *kClass = "com/popcap/SexyAppFramework/GooglePlayPurchaseDriver";
constexpr const char *kSkuClass = "com/popcap/SexyAppFramework/purchase/SkuDetails";

void ctor(DexCall &d) {
    d.c.log("[store] GooglePlayPurchaseDriver created; no billing provider is configured");
    d.ret(0);
}

void can_make_payments(DexCall &d) {
    d.c.log("[store] CanMakePayments -> false (no real billing provider)");
    d.ret_bool(false);
}

void product_type_is_supported(DexCall &d) {
    d.c.log("[store] ProductTypeIsSupported(%u) -> false", d.arg(0));
    d.ret_bool(false);
}

void request_payment(DexCall &d) {
    d.c.log("[store] RequestPayment rejected: purchases are unavailable in this PC port");
    d.ret(0);
}

void refresh(DexCall &d) {
    d.c.log("[store] Refresh ignored: no product catalogue is available");
    d.ret(0);
}

void ignored(DexCall &d) {
    d.ret(0);
}

void has_unconfirmed_payments(DexCall &d) {
    d.ret_bool(false);
}

void on_activity_result(DexCall &d) {
    d.ret_bool(false);
}

/* Defensive empty values in case an old game build asks for SKU details even
 * after CanMakePayments returned false. They never resemble a purchasable item. */
void empty_string(DexCall &d) {
    d.ret_string("");
}

}  // namespace

void register_purchase_driver(HookTable &t) {
    t.add(kClass, "<init>", ctor);
    t.add(kClass, "CanMakePayments", can_make_payments);
    t.add(kClass, "ProductTypeIsSupported", product_type_is_supported);
    t.add(kClass, "RequestPayment", request_payment);
    t.add(kClass, "Refresh", refresh);
    t.add(kClass, "ConfirmDelivery", ignored);
    t.add(kClass, "HasUnconfirmedPayments", has_unconfirmed_payments);
    t.add(kClass, "Close", ignored);
    t.add(kClass, "onActivityResult", on_activity_result);

    t.add(kSkuClass, "getSku", empty_string);
    t.add(kSkuClass, "getType", empty_string);
    t.add(kSkuClass, "getPrice", empty_string);
    t.add(kSkuClass, "getTitle", empty_string);
    t.add(kSkuClass, "getDescription", empty_string);
}

}  // namespace dex
}  // namespace pvz2native
