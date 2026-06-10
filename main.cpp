#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace std;

enum class VehicleType { Motorcycle, Car, Truck };
enum class SlotStatus { Available, Occupied };

// Limits bad input retries so the program never traps the user in an endless prompt.
constexpr int MAX_INPUT_ATTEMPTS = 5;

// Stores both machine-readable time and a clean display version.
struct TimePoint {
    time_t value{};
    string text;
};

// Converts time_t to local calendar time in a way that works in Dev-C++/MinGW and MSVC.
static bool toLocalTime(time_t value, tm& output) {
#if defined(_MSC_VER)
    return localtime_s(&output, &value) == 0;
#else
    tm* converted = localtime(&value);
    if (converted == nullptr) {
        return false;
    }
    output = *converted;
    return true;
#endif
}

// Compares only year, month, and day. Used to block past/future entry dates.
static bool isSameCalendarDate(time_t first, time_t second) {
    tm firstDate{};
    tm secondDate{};
    if (!toLocalTime(first, firstDate) || !toLocalTime(second, secondDate)) {
        return false;
    }

    return firstDate.tm_year == secondDate.tm_year &&
           firstDate.tm_mon == secondDate.tm_mon &&
           firstDate.tm_mday == secondDate.tm_mday;
}

// Parses the required date format without get_time because older Dev-C++ versions lack it.
static bool parseDateTime(const string& value, tm& parsed) {
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;

    if (sscanf(value.c_str(), "%d-%d-%d %d:%d", &year, &month, &day, &hour, &minute) != 5) {
        return false;
    }

    parsed.tm_year = year - 1900;
    parsed.tm_mon = month - 1;
    parsed.tm_mday = day;
    parsed.tm_hour = hour;
    parsed.tm_min = minute;
    parsed.tm_sec = 0;
    parsed.tm_isdst = -1;
    return true;
}

// Creates a consistent YYYY-MM-DD HH:MM string without put_time for old compiler support.
static string formatDateTime(const tm& value) {
    char buffer[20];
    snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d %02d:%02d",
             value.tm_year + 1900,
             value.tm_mon + 1,
             value.tm_mday,
             value.tm_hour,
             value.tm_min);
    return string(buffer);
}

// Removes leading and trailing spaces before validating user input.
static string trim(const string& input) {
    size_t start = 0;
    while (start < input.size() && isspace(static_cast<unsigned char>(input[start]))) {
        ++start;
    }

    size_t end = input.size();
    while (end > start && isspace(static_cast<unsigned char>(input[end - 1]))) {
        --end;
    }

    return input.substr(start, end - start);
}

// Normalizes IDs and plates so "raa-123a" and "RAA-123A" are treated the same.
static string toUpper(string value) {
    transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(toupper(ch));
    });
    return value;
}

// Shared character whitelist used by slot ID, plate number, and zone validation.
static bool containsOnlyAllowed(const string& value, bool allowDigits, bool allowSpaces, bool allowHyphen, bool allowUnderscore) {
    bool hasLetterOrDigit = false;
    for (char raw : value) {
        unsigned char ch = static_cast<unsigned char>(raw);
        if (isalpha(ch) || (allowDigits && isdigit(ch))) {
            hasLetterOrDigit = true;
            continue;
        }
        if ((allowSpaces && raw == ' ') || (allowHyphen && raw == '-') || (allowUnderscore && raw == '_')) {
            continue;
        }
        return false;
    }
    return hasLetterOrDigit;
}

// Prevents unclear values such as "A--01" or "Downtown  Zone".
static bool hasRepeatedSeparators(const string& value) {
    char previous = '\0';
    for (char ch : value) {
        if ((ch == '-' || ch == '_' || ch == ' ') && ch == previous) {
            return true;
        }
        previous = ch;
    }
    return false;
}

// Validates human-readable names such as city zones.
static bool isValidName(const string& value, size_t minLength = 2, size_t maxLength = 40) {
    if (value.size() < minLength || value.size() > maxLength) {
        return false;
    }
    if (value.front() == '-' || value.front() == ' ' || value.back() == '-' || value.back() == ' ') {
        return false;
    }
    return containsOnlyAllowed(value, false, true, true, false) && !hasRepeatedSeparators(value);
}

// Slot IDs are unique keys, so they are kept compact and safe for map lookup.
static bool isValidSlotId(const string& value) {
    if (value.size() < 2 || value.size() > 20) {
        return false;
    }
    if (value.front() == '-' || value.front() == '_' || value.back() == '-' || value.back() == '_') {
        return false;
    }
    return containsOnlyAllowed(value, true, false, true, true) && !hasRepeatedSeparators(value);
}

static bool isValidPlateNumber(const string& value) {
    if (value.size() < 3 || value.size() > 15) {
        return false;
    }
    if (value.front() == '-' || value.back() == '-') {
        return false;
    }
    return containsOnlyAllowed(value, true, false, true, false) && !hasRepeatedSeparators(value);
}

static string vehicleTypeToString(VehicleType type) {
    switch (type) {
        case VehicleType::Motorcycle:
            return "Motorcycle";
        case VehicleType::Car:
            return "Car";
        case VehicleType::Truck:
            return "Truck";
    }
    return "Unknown";
}

static string slotStatusToString(SlotStatus status) {
    return status == SlotStatus::Available ? "Available" : "Occupied";
}

static bool parseVehicleType(int option, VehicleType& type) {
    switch (option) {
        case 1:
            type = VehicleType::Motorcycle;
            return true;
        case 2:
            type = VehicleType::Car;
            return true;
        case 3:
            type = VehicleType::Truck;
            return true;
        default:
            return false;
    }
}

static string readLine(const string& prompt) {
    string value;
    cout << prompt;
    getline(cin, value);
    return trim(value);
}

static int readIntInRange(const string& prompt, int minValue, int maxValue) {
    for (int attempt = 1; attempt <= MAX_INPUT_ATTEMPTS; ++attempt) {
        string value = readLine(prompt);
        if (value.empty()) {
            cout << "Input cannot be empty. Please try again.\n";
            continue;
        }

        try {
            size_t used = 0;
            long long number = stoll(value, &used);
            if (used != value.size()) {
                throw invalid_argument("extra characters");
            }
            if (number < minValue || number > maxValue) {
                cout << "Please enter a number from " << minValue << " to " << maxValue << ".\n";
                continue;
            }
            return static_cast<int>(number);
        } catch (const exception&) {
            cout << "Invalid number. Please enter digits only.\n";
        }
    }
    throw runtime_error("Too many invalid attempts. Returning to the menu.");
}

static long long readMoney(const string& prompt) {
    for (int attempt = 1; attempt <= MAX_INPUT_ATTEMPTS; ++attempt) {
        string value = readLine(prompt);
        if (value.empty()) {
            cout << "Amount cannot be empty.\n";
            continue;
        }

        try {
            size_t used = 0;
            long long amount = stoll(value, &used);
            if (used != value.size()) {
                throw invalid_argument("extra characters");
            }
            if (amount <= 0) {
                cout << "Amount must be greater than zero.\n";
                continue;
            }
            if (amount > 10000000LL) {
                cout << "Amount is too large for an hourly parking rate.\n";
                continue;
            }
            return amount;
        } catch (const out_of_range&) {
            cout << "Amount is out of range. Please enter a smaller value.\n";
        } catch (const exception&) {
            cout << "Invalid amount. Please enter digits only.\n";
        }
    }
    throw runtime_error("Too many invalid attempts. Returning to the menu.");
}

static TimePoint readTimePoint(const string& prompt) {
    for (int attempt = 1; attempt <= MAX_INPUT_ATTEMPTS; ++attempt) {
        string value = readLine(prompt + " (YYYY-MM-DD HH:MM): ");
        if (value.empty()) {
            cout << "Time cannot be empty.\n";
            continue;
        }

        bool hasExpectedShape =
            value.size() == 16 &&
            value[4] == '-' &&
            value[7] == '-' &&
            value[10] == ' ' &&
            value[13] == ':' &&
            all_of(value.begin(), value.end(), [](unsigned char ch) {
                return isdigit(ch) || ch == '-' || ch == ' ' || ch == ':';
            });
        if (!hasExpectedShape) {
            cout << "Invalid time format. Example: 2026-06-10 08:30\n";
            continue;
        }

        tm parsed{};
        if (!parseDateTime(value, parsed)) {
            cout << "Invalid time format. Example: 2026-06-10 08:30\n";
            continue;
        }

        int enteredYear = parsed.tm_year;
        int enteredMonth = parsed.tm_mon;
        int enteredDay = parsed.tm_mday;
        int enteredHour = parsed.tm_hour;
        int enteredMinute = parsed.tm_min;
        int fullYear = enteredYear + 1900;
        if (fullYear < 2000 || fullYear > 2100) {
            cout << "Year must be from 2000 to 2100.\n";
            continue;
        }

        parsed.tm_sec = 0;
        parsed.tm_isdst = -1;
        time_t converted = mktime(&parsed);
        if (converted == static_cast<time_t>(-1)) {
            cout << "Invalid calendar date or time.\n";
            continue;
        }

        tm normalized{};
        if (!toLocalTime(converted, normalized) ||
            normalized.tm_year != enteredYear ||
            normalized.tm_mon != enteredMonth ||
            normalized.tm_mday != enteredDay ||
            normalized.tm_hour != enteredHour ||
            normalized.tm_min != enteredMinute) {
            cout << "Invalid calendar date or time.\n";
            continue;
        }

        TimePoint result;
        result.value = converted;
        result.text = formatDateTime(normalized);
        return result;
    }
    throw runtime_error("Too many invalid attempts. Returning to the menu.");
}

static long long minutesBetween(time_t start, time_t end) {
    double seconds = difftime(end, start);
    if (seconds <= 0) {
        return 0;
    }
    return static_cast<long long>(seconds / 60);
}

// Base class demonstrates abstraction and polymorphism for printable records.
class ParkingEntity {
public:
    virtual ~ParkingEntity() = default;
    virtual void printSummary() const = 0;
};

// Represents one physical parking slot and hides status updates behind methods.
class ParkingSlot : public ParkingEntity {
private:
    string slotId;
    VehicleType supportedType;
    string zone;
    SlotStatus status;

public:
    ParkingSlot(string id, VehicleType type, string slotZone)
        : slotId(move(id)), supportedType(type), zone(move(slotZone)), status(SlotStatus::Available) {}

    const string& getSlotId() const {
        return slotId;
    }

    VehicleType getSupportedType() const {
        return supportedType;
    }

    const string& getZone() const {
        return zone;
    }

    SlotStatus getStatus() const {
        return status;
    }

    void occupy() {
        status = SlotStatus::Occupied;
    }

    void release() {
        status = SlotStatus::Available;
    }

    void printSummary() const override {
        cout << left << setw(14) << slotId
             << setw(14) << vehicleTypeToString(supportedType)
             << setw(18) << zone
             << setw(12) << slotStatusToString(status) << '\n';
    }
};

// Represents a vehicle that is currently inside the parking area.
class ActiveParkingRecord : public ParkingEntity {
private:
    string plateNumber;
    VehicleType vehicleType;
    TimePoint entryTime;
    string slotId;

public:
    ActiveParkingRecord(string plate, VehicleType type, TimePoint entry, string slot)
        : plateNumber(move(plate)), vehicleType(type), entryTime(move(entry)), slotId(move(slot)) {}

    const string& getPlateNumber() const {
        return plateNumber;
    }

    VehicleType getVehicleType() const {
        return vehicleType;
    }

    const TimePoint& getEntryTime() const {
        return entryTime;
    }

    const string& getSlotId() const {
        return slotId;
    }

    void printSummary() const override {
        cout << left << setw(16) << plateNumber
             << setw(14) << vehicleTypeToString(vehicleType)
             << setw(14) << slotId
             << setw(18) << entryTime.text << '\n';
    }
};

// Stores a finished parking transaction. Rates and fees are saved here so history
// does not change when the active parking prices are updated later.
class CompletedTransaction : public ParkingEntity {
private:
    string plateNumber;
    VehicleType vehicleType;
    string slotId;
    TimePoint entryTime;
    TimePoint exitTime;
    long long durationMinutes;
    long long chargedHours;
    long long hourlyRate;
    long long totalFee;

public:
    CompletedTransaction(string plate,
                         VehicleType type,
                         string slot,
                         TimePoint entry,
                         TimePoint exitPoint,
                         long long minutes,
                         long long hours,
                         long long rate,
                         long long fee)
        : plateNumber(move(plate)),
          vehicleType(type),
          slotId(move(slot)),
          entryTime(move(entry)),
          exitTime(move(exitPoint)),
          durationMinutes(minutes),
          chargedHours(hours),
          hourlyRate(rate),
          totalFee(fee) {}

    const string& getPlateNumber() const {
        return plateNumber;
    }

    const TimePoint& getExitTime() const {
        return exitTime;
    }

    long long getTotalFee() const {
        return totalFee;
    }

    void printSummary() const override {
        cout << left << setw(16) << plateNumber
             << setw(14) << vehicleTypeToString(vehicleType)
             << setw(12) << slotId
             << setw(18) << entryTime.text
             << setw(18) << exitTime.text
             << setw(10) << durationMinutes
             << setw(8) << chargedHours
             << setw(10) << hourlyRate
             << setw(10) << totalFee << '\n';
    }
};

// Keeps the active hourly prices separate from completed transaction history.
class ParkingRatePolicy {
private:
    map<VehicleType, long long> hourlyRates;

public:
    ParkingRatePolicy() {
        hourlyRates[VehicleType::Motorcycle] = 500;
        hourlyRates[VehicleType::Car] = 1000;
        hourlyRates[VehicleType::Truck] = 2000;
    }

    long long getRate(VehicleType type) const {
        auto found = hourlyRates.find(type);
        if (found == hourlyRates.end()) {
            throw runtime_error("No parking rate configured for this vehicle type.");
        }
        return found->second;
    }

    void updateRate(VehicleType type, long long newRate) {
        hourlyRates[type] = newRate;
    }

    void printRates() const {
        cout << "\nCurrent hourly rates:\n";
        for (const auto& entry : hourlyRates) {
            cout << " - " << vehicleTypeToString(entry.first) << ": " << entry.second << " RWF/hour\n";
        }
    }
};

// Main service class that coordinates slot configuration, vehicle movement,
// billing, and reports using in-memory DSA containers only.
class SmartParkingSystem {
private:
    // Hash table: fast unique lookup by slot ID.
    unordered_map<string, ParkingSlot> slotsById;

    // Hash table: fast check that a plate is not parked twice.
    unordered_map<string, ActiveParkingRecord> activeVehiclesByPlate;

    // Dynamic array: simple traversal for reports and vehicle history.
    vector<CompletedTransaction> history;

    // Tree map + set: groups available slots by vehicle type and keeps IDs sorted.
    map<VehicleType, set<string>> availableSlotsByType;

    ParkingRatePolicy ratePolicy;

    // Chooses the first available slot for the requested vehicle type.
    string allocateSlot(VehicleType type) {
        auto& availableSlots = availableSlotsByType[type];
        if (availableSlots.empty()) {
            return "";
        }
        string slotId = *availableSlots.begin();
        availableSlots.erase(availableSlots.begin());
        slotsById.at(slotId).occupy();
        return slotId;
    }

    // Makes a slot available again after the vehicle exits.
    void releaseSlot(const string& slotId) {
        auto slot = slotsById.find(slotId);
        if (slot == slotsById.end()) {
            throw runtime_error("Allocated slot no longer exists.");
        }
        slot->second.release();
        availableSlotsByType[slot->second.getSupportedType()].insert(slotId);
    }

public:
    // Task 1: configure a new parking slot after validating uniqueness and zone data.
    bool addSlot(const string& rawSlotId, VehicleType type, const string& rawZone) {
        string slotId = toUpper(trim(rawSlotId));
        string zone = trim(rawZone);

        if (!isValidSlotId(slotId)) {
            cout << "Invalid slot ID. Use 2-20 letters/digits with optional hyphen or underscore, not at the ends.\n";
            return false;
        }
        if (!isValidName(zone)) {
            cout << "Invalid zone. Use letters, spaces, or hyphens only, for example: Downtown Zone.\n";
            return false;
        }
        if (slotsById.find(slotId) != slotsById.end()) {
            cout << "Duplicate slot ID. Each parking slot must be unique.\n";
            return false;
        }

        // Insert into both the master slot table and the available-slot index.
        slotsById.emplace(slotId, ParkingSlot(slotId, type, zone));
        availableSlotsByType[type].insert(slotId);
        cout << "Slot " << slotId << " configured successfully.\n";
        return true;
    }

    // Task 2: register vehicle entry and allocate a suitable free slot.
    bool registerEntry(const string& rawPlate, VehicleType type, const TimePoint& entryTime) {
        string plate = toUpper(trim(rawPlate));

        if (!isValidPlateNumber(plate)) {
            cout << "Invalid plate number. Use 3-15 letters/digits with optional hyphens, for example RAA-123A.\n";
            return false;
        }
        time_t currentTime = time(nullptr);
        if (!isSameCalendarDate(entryTime.value, currentTime)) {
            cout << "Entry date must be today's date. Past dates and future dates are not allowed for entry.\n";
            return false;
        }
        if (difftime(entryTime.value, currentTime) > 0) {
            cout << "Entry time cannot be in the future. Please enter the current time or an earlier time today.\n";
            return false;
        }
        if (activeVehiclesByPlate.find(plate) != activeVehiclesByPlate.end()) {
            cout << "This vehicle is already parked. Duplicate active parking is not allowed.\n";
            return false;
        }
        if (slotsById.empty()) {
            cout << "No parking slots are configured yet.\n";
            return false;
        }

        // Allocation happens only after all validation succeeds.
        string slotId = allocateSlot(type);
        if (slotId.empty()) {
            cout << "No available " << vehicleTypeToString(type) << " slot at the moment.\n";
            return false;
        }

        activeVehiclesByPlate.emplace(plate, ActiveParkingRecord(plate, type, entryTime, slotId));
        cout << "Vehicle " << plate << " registered successfully in slot " << slotId << ".\n";
        return true;
    }

    // Deletes a configured slot only when it is not occupied by a vehicle.
    bool deleteSlot(const string& rawSlotId) {
        string slotId = toUpper(trim(rawSlotId));

        if (!isValidSlotId(slotId)) {
            cout << "Invalid slot ID.\n";
            return false;
        }

        auto slot = slotsById.find(slotId);
        if (slot == slotsById.end()) {
            cout << "Slot was not found.\n";
            return false;
        }
        if (slot->second.getStatus() == SlotStatus::Occupied) {
            cout << "Cannot delete an occupied slot. Register the vehicle exit or cancel the active record first.\n";
            return false;
        }

        availableSlotsByType[slot->second.getSupportedType()].erase(slotId);
        slotsById.erase(slot);
        cout << "Slot " << slotId << " deleted successfully.\n";
        return true;
    }

    // Deletes an active parking record without billing. Used for correcting wrong entries.
    bool deleteActiveVehicle(const string& rawPlate) {
        string plate = toUpper(trim(rawPlate));

        if (!isValidPlateNumber(plate)) {
            cout << "Invalid plate number.\n";
            return false;
        }

        auto active = activeVehiclesByPlate.find(plate);
        if (active == activeVehiclesByPlate.end()) {
            cout << "Vehicle is not currently parked.\n";
            return false;
        }

        string releasedSlotId = active->second.getSlotId();
        releaseSlot(releasedSlotId);
        activeVehiclesByPlate.erase(active);
        cout << "Active vehicle record deleted and slot " << releasedSlotId << " released.\n";
        return true;
    }

    // Deletes a completed transaction by its displayed record number.
    bool deleteCompletedTransaction(size_t recordNumber) {
        if (history.empty()) {
            cout << "No completed transactions to delete.\n";
            return false;
        }
        if (recordNumber == 0 || recordNumber > history.size()) {
            cout << "Invalid transaction number. Choose a number from 1 to " << history.size() << ".\n";
            return false;
        }

        vector<CompletedTransaction>::difference_type offset =
            static_cast<vector<CompletedTransaction>::difference_type>(recordNumber - 1);
        history.erase(history.begin() + offset);
        cout << "Completed transaction #" << recordNumber << " deleted successfully.\n";
        return true;
    }

    // Task 4: process vehicle exit, calculate payment, release slot, and save history.
    bool registerExit(const string& rawPlate, const TimePoint& exitTime) {
        string plate = toUpper(trim(rawPlate));

        if (!isValidPlateNumber(plate)) {
            cout << "Invalid plate number.\n";
            return false;
        }

        auto active = activeVehiclesByPlate.find(plate);
        if (active == activeVehiclesByPlate.end()) {
            cout << "Vehicle is not currently parked.\n";
            return false;
        }

        const ActiveParkingRecord record = active->second;
        if (difftime(exitTime.value, record.getEntryTime().value) <= 0) {
            cout << "Exit time must be after the entry time (" << record.getEntryTime().text << ").\n";
            return false;
        }

        long long durationMinutes = minutesBetween(record.getEntryTime().value, exitTime.value);
        if (durationMinutes <= 0) {
            durationMinutes = 1;
        }

        // Task 3: partial hours are billed as full hours, e.g. 61 minutes = 2 hours.
        long long chargedHours = (durationMinutes + 59) / 60;
        long long hourlyRate = ratePolicy.getRate(record.getVehicleType());
        long long totalFee = chargedHours * hourlyRate;

        // Update active records before saving the completed transaction.
        releaseSlot(record.getSlotId());
        activeVehiclesByPlate.erase(active);

        // Save the rate and fee used at this exit so later price updates do not affect it.
        history.emplace_back(record.getPlateNumber(),
                             record.getVehicleType(),
                             record.getSlotId(),
                             record.getEntryTime(),
                             exitTime,
                             durationMinutes,
                             chargedHours,
                             hourlyRate,
                             totalFee);

        cout << "\nExit completed.\n";
        cout << "Plate: " << record.getPlateNumber() << '\n';
        cout << "Duration: " << durationMinutes << " minute(s), billed as " << chargedHours << " hour(s)\n";
        cout << "Hourly rate used: " << hourlyRate << " RWF\n";
        cout << "Total fee: " << totalFee << " RWF\n";
        return true;
    }

    // Controlled runtime price update. This changes future exits only.
    void updateRate(VehicleType type, long long newRate) {
        ratePolicy.updateRate(type, newRate);
        cout << vehicleTypeToString(type) << " hourly rate updated to " << newRate << " RWF.\n";
        cout << "Completed parking history remains unchanged.\n";
    }

    void printRates() const {
        ratePolicy.printRates();
    }

    size_t completedTransactionCount() const {
        return history.size();
    }

    // Report traversal: shows only slots whose current status is Available.
    void reportAvailableSlots() const {
        cout << "\nAvailable slots:\n";
        cout << left << setw(14) << "Slot ID" << setw(14) << "Type" << setw(18) << "Zone" << setw(12) << "Status" << '\n';
        cout << string(58, '-') << '\n';

        bool found = false;
        for (const auto& entry : slotsById) {
            if (entry.second.getStatus() == SlotStatus::Available) {
                entry.second.printSummary();
                found = true;
            }
        }
        if (!found) {
            cout << "No available slots found.\n";
        }
    }

    // Report traversal: sort hash-table keys before printing for readable output.
    void reportAllSlots() const {
        cout << "\nAll configured slots:\n";
        cout << left << setw(14) << "Slot ID" << setw(14) << "Type" << setw(18) << "Zone" << setw(12) << "Status" << '\n';
        cout << string(58, '-') << '\n';

        if (slotsById.empty()) {
            cout << "No slots configured yet.\n";
            return;
        }

        vector<string> ids;
        ids.reserve(slotsById.size());
        for (const auto& entry : slotsById) {
            ids.push_back(entry.first);
        }
        sort(ids.begin(), ids.end());
        for (const string& id : ids) {
            slotsById.at(id).printSummary();
        }
    }

    // Report traversal: lists active vehicles currently stored in the active hash table.
    void reportParkedVehicles() const {
        cout << "\nCurrently parked vehicles:\n";
        cout << left << setw(16) << "Plate" << setw(14) << "Type" << setw(14) << "Slot ID" << setw(18) << "Entry Time" << '\n';
        cout << string(62, '-') << '\n';

        if (activeVehiclesByPlate.empty()) {
            cout << "No vehicles are currently parked.\n";
            return;
        }

        vector<string> plates;
        plates.reserve(activeVehiclesByPlate.size());
        for (const auto& entry : activeVehiclesByPlate) {
            plates.push_back(entry.first);
        }
        sort(plates.begin(), plates.end());
        for (const string& plate : plates) {
            activeVehiclesByPlate.at(plate).printSummary();
        }
    }

    // Searches completed history for one plate number.
    void reportVehicleHistory(const string& rawPlate) const {
        string plate = toUpper(trim(rawPlate));
        if (!isValidPlateNumber(plate)) {
            cout << "Invalid plate number.\n";
            return;
        }

        cout << "\nParking history for " << plate << ":\n";
        printHistoryHeader();

        bool found = false;
        for (const auto& transaction : history) {
            if (transaction.getPlateNumber() == plate) {
                transaction.printSummary();
                found = true;
            }
        }
        if (!found) {
            cout << "No completed transactions found for this vehicle.\n";
        }
    }

    // Traverses all completed transactions.
    void reportAllHistory() const {
        cout << "\nCompleted parking transactions:\n";
        cout << left << setw(6) << "No.";
        printHistoryHeader();

        if (history.empty()) {
            cout << "No completed transactions yet.\n";
            return;
        }

        for (size_t index = 0; index < history.size(); ++index) {
            cout << left << setw(6) << (index + 1);
            history[index].printSummary();
        }
    }

    // Calculates revenue from completed transactions whose exit date matches the selected day.
    void reportDailyRevenue(const TimePoint& day) const {
        tm selectedDay{};
        if (!toLocalTime(day.value, selectedDay)) {
            cout << "Unable to process the selected date.\n";
            return;
        }

        int year = selectedDay.tm_year;
        int month = selectedDay.tm_mon;
        int monthDay = selectedDay.tm_mday;
        long long total = 0;
        int count = 0;

        for (const auto& transaction : history) {
            tm exitDay{};
            if (toLocalTime(transaction.getExitTime().value, exitDay) &&
                exitDay.tm_year == year &&
                exitDay.tm_mon == month &&
                exitDay.tm_mday == monthDay) {
                total += transaction.getTotalFee();
                ++count;
            }
        }

        cout << "\nDaily revenue for " << day.text.substr(0, 10) << ":\n";
        cout << "Completed exits: " << count << '\n';
        cout << "Total revenue: " << total << " RWF\n";
    }

    static void printHistoryHeader() {
        cout << left << setw(16) << "Plate"
             << setw(14) << "Type"
             << setw(12) << "Slot"
             << setw(18) << "Entry"
             << setw(18) << "Exit"
             << setw(10) << "Minutes"
             << setw(8) << "Hours"
             << setw(10) << "Rate"
             << setw(10) << "Fee" << '\n';
        cout << string(116, '-') << '\n';
    }
};

static VehicleType promptVehicleType() {
    cout << "\nVehicle type:\n";
    cout << "1. Motorcycle\n";
    cout << "2. Car\n";
    cout << "3. Truck\n";
    int option = readIntInRange("Choose type: ", 1, 3);

    VehicleType type;
    if (!parseVehicleType(option, type)) {
        throw runtime_error("Unsupported vehicle type selected.");
    }
    return type;
}

// Console wrapper for Task 1.
static void configureSlot(SmartParkingSystem& system) {
    string slotId = readLine("Enter slot ID: ");
    VehicleType type = promptVehicleType();
    string zone = readLine("Enter zone/location name: ");
    system.addSlot(slotId, type, zone);
}

// Console wrapper for Task 2.
static void registerVehicleEntry(SmartParkingSystem& system) {
    string plate = readLine("Enter vehicle plate number: ");
    VehicleType type = promptVehicleType();
    TimePoint entryTime = readTimePoint("Enter entry time");
    system.registerEntry(plate, type, entryTime);
}

// Console wrapper for Task 4.
static void registerVehicleExit(SmartParkingSystem& system) {
    string plate = readLine("Enter vehicle plate number: ");
    TimePoint exitTime = readTimePoint("Enter exit time");
    system.registerExit(plate, exitTime);
}

// Console wrapper for Task 3 price updates.
static void updateParkingRate(SmartParkingSystem& system) {
    VehicleType type = promptVehicleType();
    long long amount = readMoney("Enter new hourly rate in RWF: ");
    system.updateRate(type, amount);
}

// Submenu for safe delete operations.
static void showDeletionMenu(SmartParkingSystem& system) {
    bool deleting = true;
    while (deleting) {
        cout << "\n--- Delete Records ---\n";
        cout << "1. Delete available parking slot\n";
        cout << "2. Delete active vehicle record without billing\n";
        cout << "3. Delete completed transaction history record\n";
        cout << "0. Back to main menu\n";

        int choice = readIntInRange("Choose an option: ", 0, 3);
        switch (choice) {
            case 1: {
                string slotId = readLine("Enter slot ID to delete: ");
                system.deleteSlot(slotId);
                break;
            }
            case 2: {
                string plate = readLine("Enter active vehicle plate to delete: ");
                system.deleteActiveVehicle(plate);
                break;
            }
            case 3: {
                system.reportAllHistory();
                if (system.completedTransactionCount() == 0) {
                    break;
                }
                int recordNumber = readIntInRange("Enter transaction number to delete: ", 1, 1000000);
                system.deleteCompletedTransaction(static_cast<size_t>(recordNumber));
                break;
            }
            case 0:
                deleting = false;
                break;
        }
    }
}

// Submenu for operational reports required by the assignment.
static void showReports(SmartParkingSystem& system) {
    bool viewingReports = true;
    while (viewingReports) {
        cout << "\n--- Reports ---\n";
        cout << "1. Available slots\n";
        cout << "2. All parking slots\n";
        cout << "3. Currently parked vehicles\n";
        cout << "4. Vehicle history by plate\n";
        cout << "5. All completed transactions\n";
        cout << "6. Daily revenue\n";
        cout << "0. Back to main menu\n";

        int choice = readIntInRange("Choose an option: ", 0, 6);
        switch (choice) {
            case 1:
                system.reportAvailableSlots();
                break;
            case 2:
                system.reportAllSlots();
                break;
            case 3:
                system.reportParkedVehicles();
                break;
            case 4: {
                string plate = readLine("Enter plate number: ");
                system.reportVehicleHistory(plate);
                break;
            }
            case 5:
                system.reportAllHistory();
                break;
            case 6: {
                TimePoint day = readTimePoint("Enter any time on the report date");
                system.reportDailyRevenue(day);
                break;
            }
            case 0:
                viewingReports = false;
                break;
        }
    }
}

static void printMenu() {
    cout << "\n=== Kigali Smart Parking Management System ===\n";
    cout << "1. Configure parking slot\n";
    cout << "2. Register vehicle entry\n";
    cout << "3. Register vehicle exit and payment\n";
    cout << "4. Update parking price\n";
    cout << "5. Show current prices\n";
    cout << "6. Reports\n";
    cout << "7. Delete records\n";
    cout << "0. Exit\n";
}

int main() {
    SmartParkingSystem system;

    cout << "Kigali Smart Parking Management System\n";
    cout << "All data is stored in memory only and resets when the program closes.\n";

    bool running = true;
    while (running) {
        try {
            // One failed operation should not crash the whole application.
            printMenu();
            int choice = readIntInRange("Choose an option: ", 0, 7);

            switch (choice) {
                case 1:
                    configureSlot(system);
                    break;
                case 2:
                    registerVehicleEntry(system);
                    break;
                case 3:
                    registerVehicleExit(system);
                    break;
                case 4:
                    updateParkingRate(system);
                    break;
                case 5:
                    system.printRates();
                    break;
                case 6:
                    showReports(system);
                    break;
                case 7:
                    showDeletionMenu(system);
                    break;
                case 0:
                    cout << "Goodbye.\n";
                    running = false;
                    break;
            }
        } catch (const exception& error) {
            cout << "Operation failed safely: " << error.what() << '\n';
        } catch (...) {
            cout << "An unexpected error occurred, but the program recovered safely.\n";
        }
    }

    return 0;
}
