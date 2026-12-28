#include "RecoveryEngine.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <functional>
#include <sstream>

void RecoveryEngine::clear() {
    physicalStock_.clear();
    deliveries_.clear();
    corrections_.clear();
    routes_.clear();
    orders_.clear();
    committedPlanIds_.clear();
}

bool RecoveryEngine::isHigherRank(const CustomerOrder& a, const CustomerOrder& b) {
    if (a.priorityTier != b.priorityTier) return a.priorityTier < b.priorityTier;
    if (a.dispatchTime != b.dispatchTime) return a.dispatchTime < b.dispatchTime;
    return a.orderId < b.orderId;
}

uint64_t RecoveryEngine::computeStateHash() const {
    std::ostringstream oss;
    for (const auto& wh : physicalStock_) {
        for (const auto& sk : wh.second) {
            oss << "P|" << wh.first << "|" << sk.first << "|" << sk.second << "\n";
        }
    }
    for (const auto& dl : deliveries_) {
        oss << "D|" << dl.first << "|" << dl.second.warehouseId << "|" << dl.second.sku
            << "|" << dl.second.expectedQty << "|" << dl.second.actualQty << "|" << dl.second.processed << "\n";
    }
    for (const auto& cr : corrections_) {
        oss << "C|" << cr.correctionId << "|" << cr.deliveryRef << "|" << cr.deltaQty << "\n";
    }
    for (const auto& rt : routes_) {
        oss << "R|" << rt.first << "|" << rt.second.fromWarehouse << "|" << rt.second.toWarehouse
            << "|" << rt.second.travelTime << "|" << rt.second.maxCapacity << "|" << rt.second.usedCapacity << "\n";
    }
    for (const auto& od : orders_) {
        oss << "O|" << od.first << "|" << od.second.priorityTier << "|" << od.second.dispatchTime
            << "|" << od.second.dispatchWarehouse << "|" << static_cast<int>(od.second.status) << "\n";
        for (const auto& rq : od.second.requiredBySku) oss << "RQ|" << rq.first << "|" << rq.second << "\n";
        for (const auto& rs : od.second.reservedBySku) oss << "RS|" << rs.first << "|" << rs.second << "\n";
    }
    for (const auto& pid : committedPlanIds_) oss << "CP|" << pid << "\n";
    return static_cast<uint64_t>(std::hash<std::string>{}(oss.str()));
}

void RecoveryEngine::setPhysicalStock(const std::string& warehouseId, const std::string& sku, int qty) {
    physicalStock_[warehouseId][sku] = std::max(0, qty);
}

int RecoveryEngine::getPhysicalStock(const std::string& warehouseId, const std::string& sku) const {
    auto wit = physicalStock_.find(warehouseId);
    if (wit == physicalStock_.end()) return 0;
    auto sit = wit->second.find(sku);
    return (sit != wit->second.end()) ? sit->second : 0;
}

int RecoveryEngine::getReservedStock(const std::string& warehouseId, const std::string& sku) const {
    int total = 0;
    for (const auto& kv : orders_) {
        if (kv.second.dispatchWarehouse == warehouseId && kv.second.status != OrderStatus::Backordered) {
            total += kv.second.getReserved(sku);
        }
    }
    return total;
}

int RecoveryEngine::getFreeStock(const std::string& warehouseId, const std::string& sku) const {
    int phys = getPhysicalStock(warehouseId, sku);
    int res = getReservedStock(warehouseId, sku);
    return (phys > res) ? (phys - res) : 0;
}

void RecoveryEngine::addRoute(const TransferRoute& route) { routes_[route.routeId] = route; }
void RecoveryEngine::addOrder(const CustomerOrder& order) { orders_[order.orderId] = order; }

void RecoveryEngine::registerExpectedDelivery(const IncomingDelivery& delivery) {
    if (deliveries_.find(delivery.deliveryRef) == deliveries_.end()) deliveries_[delivery.deliveryRef] = delivery;
}

bool RecoveryEngine::recordSupplierDelivery(const std::string& deliveryRef, const std::string& warehouseId,
                                            const std::string& sku, int actualQty, std::string& message) {
    if (actualQty < 0) { message = "Actual delivery quantity cannot be negative."; return false; }
    auto it = deliveries_.find(deliveryRef);
    if (it != deliveries_.end() && it->second.processed) {
        message = "Duplicate delivery reference '" + deliveryRef + "' ignored; stock not added twice.";
        return false;
    }
    if (it == deliveries_.end()) {
        deliveries_[deliveryRef] = IncomingDelivery{deliveryRef, warehouseId, sku, actualQty, actualQty, true};
    } else {
        it->second.actualQty = actualQty;
        it->second.processed = true;
    }
    physicalStock_[warehouseId][sku] += actualQty;
    message = "Recorded delivery '" + deliveryRef + "': +" + std::to_string(actualQty) + " units of " + sku + " at " + warehouseId + ".";
    return true;
}

bool RecoveryEngine::correctSupplierDelivery(const std::string& correctionId, const std::string& deliveryRef,
                                             int newActualQty, std::string& message) {
    if (newActualQty < 0) { message = "Corrected quantity cannot be negative."; return false; }
    auto it = deliveries_.find(deliveryRef);
    if (it == deliveries_.end() || !it->second.processed) {
        message = "Cannot correct unprocessed or unknown delivery '" + deliveryRef + "'.";
        return false;
    }
    for (const auto& c : corrections_) {
        if (c.correctionId == correctionId) { message = "Duplicate correction ID '" + correctionId + "' ignored."; return false; }
    }
    int prev = it->second.actualQty;
    int delta = newActualQty - prev;
    if (physicalStock_[it->second.warehouseId][it->second.sku] + delta < 0) {
        message = "Correction would make physical stock negative.";
        return false;
    }
    corrections_.push_back(DeliveryCorrection{correctionId, deliveryRef, it->second.warehouseId, it->second.sku, prev, newActualQty, delta});
    it->second.actualQty = newActualQty;
    physicalStock_[it->second.warehouseId][it->second.sku] += delta;
    message = "Recorded correction '" + correctionId + "' for '" + deliveryRef + "' (delta: " + std::to_string(delta) + ").";
    return true;
}

std::vector<AffectedOrderInfo> RecoveryEngine::getAffectedOrders() const {
    std::vector<AffectedOrderInfo> affected;
    std::vector<CustomerOrder> sortedOrders;
    for (const auto& kv : orders_) sortedOrders.push_back(kv.second);
    std::sort(sortedOrders.begin(), sortedOrders.end(), isHigherRank);
    for (const auto& ord : sortedOrders) {
        if (ord.status == OrderStatus::Backordered) continue;
        AffectedOrderInfo info{ord.orderId, ord.priorityTier, ord.dispatchTime, ord.dispatchWarehouse, {}};
        for (const auto& req : ord.requiredBySku) {
            int shortQty = ord.getShortage(req.first);
            if (shortQty > 0) info.shortageBySku[req.first] = shortQty;
        }
        if (!info.shortageBySku.empty()) affected.push_back(info);
    }
    return affected;
}
RecoveryPlan RecoveryEngine::generateRecoveryPreview(const std::string& planId) const {
    RecoveryPlan plan;
    plan.planId = planId;
    plan.baselineStateHash = computeStateHash();
    plan.isValid = true;
    plan.committed = false;

    auto simStock = physicalStock_;
    auto simOrders = orders_;
    auto simRoutes = routes_;

    auto getSimReserved = [&](const std::string& wh, const std::string& sku) -> int {
        int total = 0;
        for (const auto& kv : simOrders) {
            if (kv.second.dispatchWarehouse == wh && kv.second.status != OrderStatus::Backordered)
                total += kv.second.getReserved(sku);
        }
        return total;
    };

    auto getSimFree = [&](const std::string& wh, const std::string& sku) -> int {
        int phys = 0;
        auto wit = simStock.find(wh);
        if (wit != simStock.end()) {
            auto sit = wit->second.find(sku);
            if (sit != wit->second.end()) phys = sit->second;
        }
        int res = getSimReserved(wh, sku);
        return (phys > res) ? (phys - res) : 0;
    };

    for (auto& kv : simOrders) {
        CustomerOrder& ord = kv.second;
        if (ord.status == OrderStatus::Backordered) continue;
        for (auto& rkv : ord.reservedBySku) {
            const std::string& sku = rkv.first;
            int phys = simStock[ord.dispatchWarehouse][sku];
            int otherRes = 0;
            for (const auto& okv : simOrders) {
                if (okv.first != ord.orderId && okv.second.dispatchWarehouse == ord.dispatchWarehouse &&
                    okv.second.status != OrderStatus::Backordered) otherRes += okv.second.getReserved(sku);
            }
            int maxAllowed = std::max(0, phys - otherRes);
            if (rkv.second > maxAllowed) {
                plan.decisionLogs.push_back("Order " + ord.orderId + " lost " + std::to_string(rkv.second - maxAllowed) +
                                            " promised units of " + sku + " at " + ord.dispatchWarehouse + ".");
                rkv.second = maxAllowed;
            }
        }
    }

    std::set<std::string> lockedSafeOrders;
    while (true) {
        std::vector<std::string> candidates;
        for (const auto& kv : simOrders) {
            if (kv.second.status != OrderStatus::Backordered && !lockedSafeOrders.count(kv.first) && !kv.second.isFullyCovered())
                candidates.push_back(kv.first);
        }
        if (candidates.empty()) break;

        std::sort(candidates.begin(), candidates.end(), [&](const std::string& a, const std::string& b) {
            return isHigherRank(simOrders.at(a), simOrders.at(b));
        });

        std::string targetId = candidates.front();
        CustomerOrder& target = simOrders[targetId];
        auto snapStock = simStock;
        auto snapOrders = simOrders;
        auto snapRoutes = simRoutes;
        auto snapTransfers = plan.transfers;
        auto snapDisplacements = plan.displacementChain;
        bool orderRecovered = true;

        for (const auto& reqKv : target.requiredBySku) {
            const std::string& sku = reqKv.first;
            int needed = target.getShortage(sku);
            if (needed <= 0) continue;

            int localFree = getSimFree(target.dispatchWarehouse, sku);
            if (localFree > 0) {
                int take = std::min(needed, localFree);
                target.reservedBySku[sku] += take;
                needed -= take;
                plan.decisionLogs.push_back("Order " + target.orderId + " claimed " + std::to_string(take) + " local free units of " + sku + ".");
            }
            if (needed <= 0) continue;

            std::vector<std::string> eligibleRouteIds;
            for (const auto& rkv : simRoutes) {
                if (rkv.second.toWarehouse == target.dispatchWarehouse && rkv.second.travelTime <= target.dispatchTime && rkv.second.remainingCapacity() > 0)
                    eligibleRouteIds.push_back(rkv.first);
            }
            std::sort(eligibleRouteIds.begin(), eligibleRouteIds.end(), [&](const std::string& a, const std::string& b) {
                if (simRoutes.at(a).travelTime != simRoutes.at(b).travelTime) return simRoutes.at(a).travelTime < simRoutes.at(b).travelTime;
                return simRoutes.at(a).fromWarehouse < simRoutes.at(b).fromWarehouse;
            });

            for (const std::string& rId : eligibleRouteIds) {
                if (needed <= 0) break;
                TransferRoute& rt = simRoutes[rId];
                int srcFree = getSimFree(rt.fromWarehouse, sku);
                if (rt.remainingCapacity() > 0 && srcFree > 0) {
                    int move = std::min({needed, rt.remainingCapacity(), srcFree});
                    simStock[rt.fromWarehouse][sku] -= move;
                    simStock[rt.toWarehouse][sku] += move;
                    rt.usedCapacity += move;
                    target.reservedBySku[sku] += move;
                    needed -= move;
                    plan.transfers.push_back(TransferAction{rt.routeId, rt.fromWarehouse, rt.toWarehouse, sku, move, target.orderId, ""});
                    plan.decisionLogs.push_back("Transferred " + std::to_string(move) + " free units of " + sku + " via " + rt.routeId + " for " + target.orderId + ".");
                }
            }
            if (needed <= 0) continue;

            for (const std::string& rId : eligibleRouteIds) {
                if (needed <= 0) break;
                TransferRoute& rt = simRoutes[rId];
                if (rt.remainingCapacity() <= 0) continue;
                std::vector<std::string> donorIds;
                for (const auto& okv : simOrders) {
                    const CustomerOrder& donor = okv.second;
                    if (donor.orderId != target.orderId && donor.status != OrderStatus::Backordered &&
                        donor.dispatchWarehouse == rt.fromWarehouse && donor.getReserved(sku) > 0 && isHigherRank(target, donor))
                        donorIds.push_back(donor.orderId);
                }
                std::sort(donorIds.begin(), donorIds.end(), [&](const std::string& a, const std::string& b) {
                    return isHigherRank(simOrders.at(b), simOrders.at(a));
                });

                for (const std::string& dId : donorIds) {
                    if (needed <= 0 || rt.remainingCapacity() <= 0) break;
                    CustomerOrder& donor = simOrders[dId];
                    int steal = std::min({needed, rt.remainingCapacity(), donor.getReserved(sku)});
                    if (steal <= 0) continue;
                    donor.reservedBySku[sku] -= steal;
                    simStock[rt.fromWarehouse][sku] -= steal;
                    simStock[rt.toWarehouse][sku] += steal;
                    rt.usedCapacity += steal;
                    target.reservedBySku[sku] += steal;
                    needed -= steal;
                    lockedSafeOrders.erase(donor.orderId);
                    if (donor.status == OrderStatus::Safe) donor.status = OrderStatus::Pending;

                    plan.transfers.push_back(TransferAction{rt.routeId, rt.fromWarehouse, rt.toWarehouse, sku, steal, target.orderId, donor.orderId});
                    std::string reason = "Displaced " + std::to_string(steal) + " units of " + sku + " from " + donor.orderId + " to " + target.orderId + " via " + rt.routeId;
                    plan.displacementChain.push_back(DisplacementRecord{sku, steal, donor.orderId, target.orderId, rt.routeId, reason});
                    plan.decisionLogs.push_back(reason + ".");
                }
            }
            if (needed > 0) { orderRecovered = false; break; }
        }

        if (orderRecovered && target.isFullyCovered()) {
            target.status = OrderStatus::Safe;
            lockedSafeOrders.insert(target.orderId);
            plan.decisionLogs.push_back("Order " + target.orderId + " marked SAFE.");
        } else {
            simStock = snapStock; simOrders = snapOrders; simRoutes = snapRoutes;
            plan.transfers = snapTransfers; plan.displacementChain = snapDisplacements;
            CustomerOrder& failed = simOrders[targetId];
            for (auto& rkv : failed.reservedBySku) rkv.second = 0;
            failed.status = OrderStatus::Backordered;
            plan.decisionLogs.push_back("Order " + failed.orderId + " rolled back and marked BACKORDERED.");
        }
    }

    for (auto& kv : simOrders) {
        if (kv.second.status == OrderStatus::Pending && kv.second.isFullyCovered()) kv.second.status = OrderStatus::Safe;
    }
    plan.proposedPhysicalStock = simStock;
    plan.proposedOrders = simOrders;
    for (const auto& rkv : simRoutes) plan.proposedRoutes.push_back(rkv.second);

    int safeC = 0, backC = 0;
    for (const auto& kv : simOrders) {
        if (kv.second.status == OrderStatus::Safe) safeC++;
        else if (kv.second.status == OrderStatus::Backordered) backC++;
    }
    plan.summaryMessage = "Preview generated: " + std::to_string(safeC) + " Safe, " + std::to_string(backC) + " Backordered.";
    return plan;
}
bool RecoveryEngine::commitRecoveryPlan(RecoveryPlan& plan, std::string& message) {
    if (!plan.isValid) { message = "Cannot commit an invalid recovery plan."; return false; }
    if (plan.committed || committedPlanIds_.count(plan.planId)) { message = "Recovery plan '" + plan.planId + "' was already committed."; return false; }
    if (computeStateHash() != plan.baselineStateHash) { message = "Commit rejected: state changed since preview."; return false; }
    physicalStock_ = plan.proposedPhysicalStock;
    orders_ = plan.proposedOrders;
    for (const auto& rt : plan.proposedRoutes) routes_[rt.routeId] = rt;
    plan.committed = true;
    committedPlanIds_.insert(plan.planId);
    message = "Recovery plan '" + plan.planId + "' committed successfully.";
    return true;
}

bool RecoveryEngine::saveStateAtomic(const std::string& filePath, bool simulateCrashBeforeRename, std::string& error) const {
    std::string tempPath = filePath + ".tmp";
    std::ofstream out(tempPath, std::ios::trunc);
    if (!out.is_open()) { error = "Failed to open temp file."; return false; }
    out << "SAIF008_STATE_V1\n";
    for (const auto& wh : physicalStock_)
        for (const auto& sk : wh.second) out << "STOCK|" << wh.first << "|" << sk.first << "|" << sk.second << "\n";
    for (const auto& dl : deliveries_) {
        const auto& d = dl.second;
        out << "DELIVERY|" << d.deliveryRef << "|" << d.warehouseId << "|" << d.sku << "|" << d.expectedQty << "|" << d.actualQty << "|" << (d.processed ? 1 : 0) << "\n";
    }
    for (const auto& c : corrections_)
        out << "CORRECTION|" << c.correctionId << "|" << c.deliveryRef << "|" << c.warehouseId << "|" << c.sku << "|" << c.previousActualQty << "|" << c.newActualQty << "|" << c.deltaQty << "\n";
    for (const auto& rt : routes_) {
        const auto& r = rt.second;
        out << "ROUTE|" << r.routeId << "|" << r.fromWarehouse << "|" << r.toWarehouse << "|" << r.travelTime << "|" << r.maxCapacity << "|" << r.usedCapacity << "\n";
    }
    for (const auto& od : orders_) {
        const auto& o = od.second;
        out << "ORDER|" << o.orderId << "|" << o.priorityTier << "|" << o.dispatchTime << "|" << o.dispatchWarehouse << "|" << static_cast<int>(o.status) << "\n";
        for (const auto& rq : o.requiredBySku) out << "REQ|" << o.orderId << "|" << rq.first << "|" << rq.second << "\n";
        for (const auto& rs : o.reservedBySku) out << "RES|" << o.orderId << "|" << rs.first << "|" << rs.second << "\n";
    }
    for (const auto& pid : committedPlanIds_) out << "COMMITTED_PLAN|" << pid << "\n";
    out.flush();
    if (!out.good()) { out.close(); error = "Flush error."; return false; }
    out.close();
    if (simulateCrashBeforeRename) { error = "Simulated crash before rename."; return false; }
    std::remove(filePath.c_str());
    if (std::rename(tempPath.c_str(), filePath.c_str()) != 0) { error = "Atomic rename failed."; return false; }
    return true;
}

bool RecoveryEngine::loadState(const std::string& filePath, std::string& error) {
    std::ifstream in(filePath);
    if (!in.is_open()) { error = "Could not open state file."; return false; }
    std::string header;
    if (!std::getline(in, header) || header != "SAIF008_STATE_V1") { error = "Invalid header."; return false; }
    clear();
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::vector<std::string> parts;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '|')) parts.push_back(item);
        if (parts.empty()) continue;
        if (parts[0] == "STOCK" && parts.size() == 4) physicalStock_[parts[1]][parts[2]] = std::stoi(parts[3]);
        else if (parts[0] == "DELIVERY" && parts.size() == 7) deliveries_[parts[1]] = IncomingDelivery{parts[1], parts[2], parts[3], std::stoi(parts[4]), std::stoi(parts[5]), parts[6] == "1"};
        else if (parts[0] == "CORRECTION" && parts.size() == 8) corrections_.push_back(DeliveryCorrection{parts[1], parts[2], parts[3], parts[4], std::stoi(parts[5]), std::stoi(parts[6]), std::stoi(parts[7])});
        else if (parts[0] == "ROUTE" && parts.size() == 7) routes_[parts[1]] = TransferRoute{parts[1], parts[2], parts[3], std::stoi(parts[4]), std::stoi(parts[5]), std::stoi(parts[6])};
        else if (parts[0] == "ORDER" && parts.size() == 6) {
            CustomerOrder o; o.orderId = parts[1]; o.priorityTier = std::stoi(parts[2]); o.dispatchTime = std::stoll(parts[3]); o.dispatchWarehouse = parts[4]; o.status = static_cast<OrderStatus>(std::stoi(parts[5]));
            orders_[o.orderId] = o;
        } else if (parts[0] == "REQ" && parts.size() == 4) orders_[parts[1]].requiredBySku[parts[2]] = std::stoi(parts[3]);
        else if (parts[0] == "RES" && parts.size() == 4) orders_[parts[1]].reservedBySku[parts[2]] = std::stoi(parts[3]);
        else if (parts[0] == "COMMITTED_PLAN" && parts.size() == 2) committedPlanIds_.insert(parts[1]);
    }
    return true;
}

std::vector<SupervisorRecommendation> RecoveryEngine::analyzeBottlenecks(const RecoveryPlan& plan) const {
    std::vector<SupervisorRecommendation> recs;
    for (const auto& kv : plan.proposedOrders) {
        const CustomerOrder& ord = kv.second;
        if (ord.status != OrderStatus::Backordered) continue;
        for (const auto& req : ord.requiredBySku) {
            int shortUnits = req.second;
            bool foundRoute = false;
            for (const auto& rt : plan.proposedRoutes) {
                if (rt.toWarehouse == ord.dispatchWarehouse) {
                    foundRoute = true;
                    if (rt.travelTime > ord.dispatchTime) {
                        recs.push_back({ord.orderId, "Dispatch Deadline", rt.routeId, shortUnits,
                            "Route " + rt.routeId + " takes " + std::to_string(rt.travelTime) + " mins vs deadline " + std::to_string(ord.dispatchTime) + " mins."});
                    } else if (rt.remainingCapacity() < shortUnits) {
                        recs.push_back({ord.orderId, "Route Capacity", rt.routeId, shortUnits - rt.remainingCapacity(),
                            "Route " + rt.routeId + " is full (" + std::to_string(rt.usedCapacity) + "/" + std::to_string(rt.maxCapacity) + ")."});
                    }
                }
            }
            if (!foundRoute) recs.push_back({ord.orderId, "No Inbound Route", ord.dispatchWarehouse, shortUnits, "No inbound route to " + ord.dispatchWarehouse + "."});
        }
    }
    return recs;
}

const std::map<std::string, std::map<std::string, int>>& RecoveryEngine::getAllPhysicalStock() const { return physicalStock_; }
const std::map<std::string, IncomingDelivery>& RecoveryEngine::getAllDeliveries() const { return deliveries_; }
const std::vector<DeliveryCorrection>& RecoveryEngine::getAllCorrections() const { return corrections_; }
const std::map<std::string, TransferRoute>& RecoveryEngine::getAllRoutes() const { return routes_; }
const std::map<std::string, CustomerOrder>& RecoveryEngine::getAllOrders() const { return orders_; }
