# Kigali Smart Parking Management System

This is a console-based C++ Smart Parking Management System for Kigali City. It uses in-memory data structures only, so all records reset when the program exits.

## Compile and Run

This program needs **C++11 or newer**. If Dev-C++ shows an error inside `bits/c++0x_warning.h`, the compiler is still using an old C++ standard.

### Dev-C++ (important)

1. Open `main.cpp` in Dev-C++ (not a library header file).
2. Go to **Tools → Compiler Options**.
3. Check **Add the following commands when calling compiler**.
4. In the box below, add:

```text
-std=c++11
```

5. Click **OK**.
6. Press **F9** (Compile & Run) again.

If it still fails, your MinGW version may be too old. Install a newer Dev-C++ (Embarcadero Dev-C++) or use MSYS2/MinGW with a recent `g++`.

### Command line (g++)

```bash
g++ -std=c++11 -Wall -Wextra main.cpp -o smart_parking
./smart_parking
```

On Windows PowerShell:

```powershell
g++ -std=c++11 -Wall -Wextra main.cpp -o smart_parking.exe
.\smart_parking.exe
```

## Default Parking Rates

- Motorcycle: 500 RWF per hour
- Car: 1,000 RWF per hour
- Truck: 2,000 RWF per hour

The truck tariff is included because trucks are a required vehicle type. Prices can be updated while the program is running. Completed history stores the actual hourly rate and total fee used at exit time, so later price updates do not change previous transactions.

## Data Structures Used

Linear data structure:

- `vector<CompletedTransaction>` stores completed parking history in sequence. It is good for traversal, reports, and deleting a transaction by its displayed record number.

Non-linear data structures:

- `unordered_map<string, ParkingSlot>` stores slots by unique slot ID for fast lookup.
- `unordered_map<string, ActiveParkingRecord>` stores active vehicles by unique plate number, preventing duplicate active parking.
- `map<VehicleType, set<string>>` stores available slots by vehicle type and keeps slot allocation deterministic.
- `map<VehicleType, long long>` stores current hourly prices by vehicle type.

## Validation and Safeguards

The program validates:

- Empty inputs.
- Non-numeric menu choices and prices.
- Negative, zero, and very large parking prices.
- Invalid slot IDs.
- Duplicate slot IDs.
- Invalid zone names. Zone names allow letters, spaces, and hyphens only.
- Invalid plate numbers. Plates allow letters, digits, and hyphens only.
- Duplicate active vehicle entries.
- Entry when no matching parking slot is available.
- Entry dates in the past or future. Entry must use today's date only.
- Entry times later than the current time.
- Exit for vehicles that are not currently parked.
- Exit times that are not after entry times.
- Invalid dates and invalid time formats.
- Dates outside the supported year range of 2000 to 2100.
- Partial-hour billing, rounded up to the next full hour.
- Repeated invalid input. Input prompts allow up to 5 attempts, then safely return to the menu instead of looping forever.

## Menu Overview

1. Configure parking slot
2. Register vehicle entry
3. Register vehicle exit and payment
4. Update parking price
5. Show current prices
6. Reports
7. Delete records
0. Exit

Reports include available slots, all slots, currently parked vehicles, vehicle history by plate, all completed transactions, and daily revenue.

Delete records includes:

- Delete an available parking slot.
- Delete an active vehicle record without billing, which also releases its slot.
- Delete a completed transaction history record by its displayed number.

## Sample Test Inputs

1. Configure a car slot:
   - Slot ID: `A-01`
   - Type: `2`
   - Zone: `Downtown Zone`

2. Register vehicle entry:
   - Plate: `RAA-123A`
   - Type: `2`
   - Entry time: `2026-06-10 08:00`

3. Try duplicate entry:
   - Plate: `RAA-123A`
   - The system rejects it because the vehicle is already parked.

4. Register exit:
   - Plate: `RAA-123A`
   - Exit time: `2026-06-10 09:20`
   - The system bills 2 hours.

5. Update car price:
   - Type: `2`
   - New rate: `1500`
   - Previous completed records remain unchanged.
