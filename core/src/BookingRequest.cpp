#include "BookingRequest.h"

#include <iostream>

#include "Exceptions.h"
#include "Utils.h"

namespace {

void validateRequestStatus(const RequestData& data) {
    switch (data.status) {
    case RequestStatus::PENDING:
        if (data.sessionId != 0) {
            throw ValidationException("ожидающая заявка не может быть привязана к сессии");
        }
        if (!data.decisionNote.empty()) {
            throw ValidationException("ожидающая заявка не должна содержать причину решения");
        }
        break;
    case RequestStatus::APPROVED:
        if (data.sessionId <= 0) {
            throw ValidationException("одобренная заявка должна указывать созданную сессию");
        }
        break;
    case RequestStatus::REJECTED:
        if (data.decisionNote.empty()) {
            throw ValidationException("при отклонении заявки необходимо указать причину");
        }
        if (data.sessionId != 0) {
            throw ValidationException("отклонённая заявка не может быть привязана к сессии");
        }
        break;
    case RequestStatus::CANCELLED:
        if (data.sessionId != 0) {
            throw ValidationException("отменённая заявка не может быть привязана к сессии");
        }
        break;
    }
}

}  // namespace

std::string toString(RequestStatus s) {
    switch (s) {
    case RequestStatus::PENDING: return "PENDING";
    case RequestStatus::APPROVED: return "APPROVED";
    case RequestStatus::REJECTED: return "REJECTED";
    case RequestStatus::CANCELLED: return "CANCELLED";
    }
    return "?";
}

std::string statusLabel(RequestStatus s) {
    switch (s) {
    case RequestStatus::PENDING: return "ожидает";
    case RequestStatus::APPROVED: return "одобрена";
    case RequestStatus::REJECTED: return "отклонена";
    case RequestStatus::CANCELLED: return "отменена";
    }
    return "?";
}

RequestStatus requestStatusFromString(const std::string& s) {
    for (auto st : {
             RequestStatus::PENDING,
             RequestStatus::APPROVED,
             RequestStatus::REJECTED,
             RequestStatus::CANCELLED }) {
        if (toString(st) == s) return st;
    }
    throw ValidationException("неизвестный статус заявки: " + s);
}

BookingRequest::BookingRequest(RequestData data) : d_(std::move(data)) {
    d_.comment = util::trim(d_.comment);
    d_.decisionNote = util::trim(d_.decisionNote);
    validate();
}

void BookingRequest::validate() const {
    if (d_.id < 0) {
        throw ValidationException("id заявки не может быть отрицательным");
    }
    if (d_.clientId <= 0) {
        throw ValidationException("в заявке должен быть указан клиент");
    }
    if (d_.projectId < 0) {
        throw ValidationException("некорректный идентификатор проекта в заявке");
    }
    if (requiresProject(d_.type) && d_.projectId == 0) {
        throw ValidationException("для заявки этого типа необходимо указать проект");
    }
    if (d_.typeParam < 1) {
        throw ValidationException("параметр сессии в заявке должен быть не меньше 1");
    }
    if (!(d_.hours >= Session::kMinHours && d_.hours <= Session::kMaxHours)) {
        throw ValidationException("длительность в заявке должна быть от 0.5 до 12 часов");
    }
    if (d_.preferredRoomId < 0 || d_.preferredEngineerId < 0) {
        throw ValidationException("некорректный идентификатор предпочитаемого зала или звукорежиссёра");
    }
    if (util::utf8Length(d_.comment) > kMaxCommentLength) {
        throw ValidationException("комментарий к заявке не должен превышать 500 символов");
    }
    if (util::utf8Length(d_.decisionNote) > kMaxDecisionNoteLength) {
        throw ValidationException("причина решения по заявке не должна превышать 300 символов");
    }
    if (d_.sessionId < 0) {
        throw ValidationException("некорректный идентификатор сессии в заявке");
    }

    validateRequestStatus(d_);
}

void BookingRequest::setId(int id) {
    if (id < 0) {
        throw ValidationException("id заявки не может быть отрицательным");
    }
    d_.id = id;
}

void BookingRequest::approve(int sessionId, const DateTime& decidedAt) {
    if (d_.status != RequestStatus::PENDING) {
        throw InvalidStatusTransitionException(statusLabel(d_.status), statusLabel(RequestStatus::APPROVED));
    }
    if (sessionId <= 0) {
        throw ValidationException("идентификатор созданной сессии должен быть положительным");
    }
    d_.status = RequestStatus::APPROVED;
    d_.sessionId = sessionId;
    d_.decidedAt = decidedAt;
    d_.decisionNote.clear();
}

void BookingRequest::reject(const std::string& reason, const DateTime& decidedAt) {
    if (d_.status != RequestStatus::PENDING) {
        throw InvalidStatusTransitionException(statusLabel(d_.status), statusLabel(RequestStatus::REJECTED));
    }
    const std::string trimmed = util::trim(reason);
    if (trimmed.empty()) {
        throw ValidationException("причина отклонения заявки не может быть пустой");
    }
    if (util::utf8Length(trimmed) > kMaxDecisionNoteLength) {
        throw ValidationException("причина отклонения заявки не должна превышать 300 символов");
    }
    d_.status = RequestStatus::REJECTED;
    d_.decisionNote = trimmed;
    d_.decidedAt = decidedAt;
    d_.sessionId = 0;
}

void BookingRequest::cancel(const DateTime& decidedAt) {
    if (d_.status != RequestStatus::PENDING) {
        throw InvalidStatusTransitionException(statusLabel(d_.status), statusLabel(RequestStatus::CANCELLED));
    }
    d_.status = RequestStatus::CANCELLED;
    d_.decidedAt = decidedAt;
    d_.sessionId = 0;
}

std::string BookingRequest::toRecord() const {
    const std::string decidedStr =
        (d_.status == RequestStatus::PENDING) ? std::string() : d_.decidedAt.toString();

    return "REQUEST|" + std::to_string(d_.id) + "|" + std::to_string(d_.clientId) + "|" +
        std::to_string(d_.projectId) + "|" + ::toString(d_.type) + "|" +
        std::to_string(d_.typeParam) + "|" + d_.desiredStart.toString() + "|" +
        util::num(d_.hours) + "|" + std::to_string(d_.preferredRoomId) + "|" +
        std::to_string(d_.preferredEngineerId) + "|" + util::escape(d_.comment) + "|" +
        d_.createdAt.toString() + "|" + ::toString(d_.status) + "|" + decidedStr + "|" +
        util::escape(d_.decisionNote) + "|" + std::to_string(d_.sessionId);
}

BookingRequest BookingRequest::fromFields(const std::vector<std::string>& f) {
    if (f.size() != 15) {
        throw ValidationException("запись «REQUEST» должна содержать 15 полей");
    }

    RequestData d;
    d.id = util::parseInt(f[0], "id заявки");
    d.clientId = util::parseInt(f[1], "клиент");
    d.projectId = util::parseInt(f[2], "проект");
    d.type = sessionTypeFromString(f[3]);
    d.typeParam = util::parseInt(f[4], "параметр типа сессии");
    d.desiredStart = DateTime::parse(f[5]);
    d.hours = util::parseDouble(f[6], "длительность");
    d.preferredRoomId = util::parseInt(f[7], "предпочитаемый зал");
    d.preferredEngineerId = util::parseInt(f[8], "предпочитаемый инженер");
    d.comment = f[9];
    d.createdAt = DateTime::parse(f[10]);
    d.status = requestStatusFromString(f[11]);
    if (!util::trim(f[12]).empty()) {
        d.decidedAt = DateTime::parse(f[12]);
    }
    d.decisionNote = f[13];
    d.sessionId = util::parseInt(f[14], "id сессии");

    return BookingRequest(std::move(d));
}

std::ostream& operator<<(std::ostream& os, const BookingRequest& r) {
    os << "[Заявка #" << r.getId() << " | " << statusLabel(r.getStatus()) << "] "
        << "желаемое время: " << r.getDesiredStart() << " (" << r.getHours() << " ч)"
        << " | тип: " << toString(r.getType()) << " (" << r.getTypeParam() << ")"
        << " | клиент #" << r.getClientId();
    if (r.getProjectId() != 0) os << " | проект #" << r.getProjectId();
    if (r.getPreferredRoomId() != 0) os << " | зал #" << r.getPreferredRoomId();
    if (r.getPreferredEngineerId() != 0) os << " | инженер #" << r.getPreferredEngineerId();
    if (r.getSessionId() != 0) os << " | сессия #" << r.getSessionId();
    if (!r.getDecisionNote().empty()) os << " | примечание: " << r.getDecisionNote();
    return os;
}