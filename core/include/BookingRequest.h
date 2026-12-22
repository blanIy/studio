#pragma once

#include <iosfwd>
#include <string>
#include <vector>

#include "DateTime.h"
#include "Session.h"

enum class RequestStatus { PENDING, APPROVED, REJECTED, CANCELLED };

std::string toString(RequestStatus s);
std::string statusLabel(RequestStatus s);
RequestStatus requestStatusFromString(const std::string& s);

struct RequestData {
    int id = 0;
    int clientId = 0;
    int projectId = 0;
    SessionType type = SessionType::RECORDING;
    int typeParam = 1;
    DateTime desiredStart;
    double hours = 1.0;
    int preferredRoomId = 0;
    int preferredEngineerId = 0;
    std::string comment;
    DateTime createdAt;
    RequestStatus status = RequestStatus::PENDING;
    DateTime decidedAt;
    std::string decisionNote;
    int sessionId = 0;
};

class BookingRequest {
public:
    static constexpr std::size_t kMaxCommentLength = 500;
    static constexpr std::size_t kMaxDecisionNoteLength = 300;

    BookingRequest() = default;
    explicit BookingRequest(RequestData data);

    int getId() const { return d_.id; }
    int getClientId() const { return d_.clientId; }
    int getProjectId() const { return d_.projectId; }
    SessionType getType() const { return d_.type; }
    int getTypeParam() const { return d_.typeParam; }
    const DateTime& getDesiredStart() const { return d_.desiredStart; }
    double getHours() const { return d_.hours; }
    int getPreferredRoomId() const { return d_.preferredRoomId; }
    int getPreferredEngineerId() const { return d_.preferredEngineerId; }
    const std::string& getComment() const { return d_.comment; }
    const DateTime& getCreatedAt() const { return d_.createdAt; }
    RequestStatus getStatus() const { return d_.status; }
    const DateTime& getDecidedAt() const { return d_.decidedAt; }
    const std::string& getDecisionNote() const { return d_.decisionNote; }
    int getSessionId() const { return d_.sessionId; }

    void setId(int id);

    void approve(int sessionId, const DateTime& decidedAt);
    void reject(const std::string& reason, const DateTime& decidedAt);
    void cancel(const DateTime& decidedAt);

    std::string toRecord() const;
    static BookingRequest fromFields(const std::vector<std::string>& f);

    bool operator==(const BookingRequest& o) const { return d_.id == o.d_.id; }

private:
    void validate() const;

    RequestData d_;

private:
    std::ostream& writeTo(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const BookingRequest& r) { return r.writeTo(os); }
};

