#pragma once

#include <string>
#include <vector>

#include "AuthService.h"
#include "BookingRequest.h"
#include "DateTime.h"
#include "Studio.h"
#include "User.h"

class BookingService {
public:
    BookingService(Studio& studio, AuthService& auth);

    int submit(RequestData data, const DateTime& now);
    void cancel(int requestId, const DateTime& now);
    int approve(int requestId, const ApprovalData& data, const DateTime& now);
    void reject(int requestId, const std::string& reason, const DateTime& now);

    std::vector<Assignment> availableAssignments(int requestId) const;
    std::vector<const BookingRequest*> visibleRequests() const;
    std::vector<const BookingRequest*> pendingForReview() const;

private:
    const User& requireLoggedIn() const;

    Studio& studio_;
    AuthService& auth_;
};