#include "BookingService.h"

#include "Algorithms.h"
#include "Exceptions.h"
#include "Permissions.h"

BookingService::BookingService(Studio& studio, AuthService& auth)
    : studio_(studio), auth_(auth) {
}

const User& BookingService::requireLoggedIn() const {
    const User* u = auth_.currentUser();
    if (!u) {
        throw AuthenticationException();
    }
    return *u;
}

int BookingService::submit(RequestData data, const DateTime& now) {
    const User& user = requireLoggedIn();
    auth_.require(Permission::RequestBooking);

    if (user.getRole() == Role::CLIENT) {
        const int ownClientId = user.getLinkedPersonId();
        if (data.clientId != 0 && data.clientId != ownClientId) {
            throw PermissionDeniedException("подача заявки от имени другого клиента");
        }
        data.clientId = ownClientId;
    }
    else if (user.getRole() == Role::ADMIN) {
        if (data.clientId <= 0) {
            throw ValidationException("администратор должен указать клиента в заявке");
        }
    }
    else {
        throw PermissionDeniedException("подача заявки на бронирование");
    }

    return studio_.orderOps().submitRequest(std::move(data), now);
}

void BookingService::cancel(int requestId, const DateTime& now) {
    const User& user = requireLoggedIn();
    const BookingRequest& req = studio_.queries().requests().get(requestId);

    if (user.getRole() == Role::ADMIN) {
        auth_.require(Permission::ConfirmSessions);
        studio_.orderOps().cancelRequest(requestId, now);
        return;
    }
    if (user.getRole() == Role::CLIENT) {
        auth_.require(Permission::RequestBooking);
        if (req.getClientId() != user.getLinkedPersonId()) {
            throw PermissionDeniedException("отмена чужой заявки");
        }
        studio_.orderOps().cancelRequest(requestId, now);
        return;
    }
    throw PermissionDeniedException("отмена заявки на бронирование");
}

int BookingService::approve(int requestId, const ApprovalData& data, const DateTime& now) {
    requireLoggedIn();
    auth_.require(Permission::ConfirmSessions);
    return studio_.orderOps().approveRequest(requestId, data, now);
}

void BookingService::reject(int requestId, const std::string& reason, const DateTime& now) {
    requireLoggedIn();
    auth_.require(Permission::ConfirmSessions);
    studio_.orderOps().rejectRequest(requestId, reason, now);
}

std::vector<Assignment> BookingService::availableAssignments(int requestId) const {
    requireLoggedIn();
    auth_.require(Permission::ConfirmSessions);
    return studio_.orderOps().availableAssignments(requestId);
}

std::vector<const BookingRequest*> BookingService::visibleRequests() const {
    const User& user = requireLoggedIn();
    if (user.getRole() == Role::ADMIN) {
        std::vector<const BookingRequest*> all;
        for (const auto& r : studio_.queries().requests()) {
            all.push_back(&r);
        }
        mergeSort(all, [](const BookingRequest* a, const BookingRequest* b) {
            if (a->getCreatedAt() != b->getCreatedAt()) return a->getCreatedAt() > b->getCreatedAt();
            return a->getId() > b->getId();
            });
        return all;
    }
    if (user.getRole() == Role::CLIENT) {
        auth_.require(Permission::RequestBooking);
        return studio_.orderOps().requestsOfClient(user.getLinkedPersonId());
    }
    throw PermissionDeniedException("просмотр заявок на бронирование");
}

std::vector<const BookingRequest*> BookingService::pendingForReview() const {
    requireLoggedIn();
    auth_.require(Permission::ConfirmSessions);
    return studio_.orderOps().pendingRequests();
}