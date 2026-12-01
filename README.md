# CampusFind — Campus Lost & Found Management System

**DSA Group 05 Project — C++17 OOP Backend + Native Windows Desktop UI**

## Architecture

### Backend (`src/backend/`) — 100% UI-Independent C++17
- `Report`: Lost/Found report model with `YYYY-MM-DD` validation and status tracking (`Active` / `Resolved`).
- `LinkedList`: Manually implemented singly linked list serving as the primary report storage.
- `HashTable`: Manually implemented hash table with Separate Chaining for O(1) average lookup by ID, kept synchronized with `LinkedList`.
- `ClaimQueue`: Manually implemented FIFO queue for pending ownership claim requests (manual operator verification required).
- `HistoryStack`: Dual manually implemented LIFO stacks for Undo/Redo on Add, Update, and Delete operations.
- `Matcher`: Weighted scoring algorithm (0–12 points) comparing Lost reports against Active Found reports with human-readable match reasons.
- `LostFoundSystem`: Service facade coordinating all data structures, validation, and CSV persistence (`data/reports.csv`).

### Desktop UI (`src/ui/`) — Native Windows Win32 + GDI+
- Adminex-inspired light dashboard layout (`Overview`, `All Reports`, `Lost Items`, `Found Items`, `Smart Matching`, `Claims Queue`, `About`).
- Global live search, Undo/Redo toolbar controls, `+ New Report` modal, Report Details modal, Smart Matching score bars & reasons, and FIFO Operator Claim Review.
- Statically linked into a standalone portable `CampusLostFound.exe` requiring no external runtime DLLs beyond standard Windows system libraries.

> **Note:** Qt 6 was not installed in the build environment, so the desktop UI was built in native C++17 (Win32 + GDI+) while keeping `CampusLostFoundBackend` completely decoupled for optional future Qt 6 integration.

## Build Instructions (Windows MinGW-W64 + CMake)

```powershell
$env:PATH = "C:\Program Files\CodeBlocks\MinGW\bin;" + $env:PATH
cmake -S . -B build -G "Ninja" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Outputs:
- `build/CampusLostFound.exe` (Desktop GUI application)
- `build/CampusLostFoundTests.exe` (Automated backend test suite)
