# Architecture

```mermaid
flowchart TD
    UI["Console UI"] --> P["Planner"]
    P --> S["Task vector and ID index"]
    P --> H["Indexed heap of open task IDs"]
    P --> U["Undo stack"]
    P --> F["Versioned save file"]
    S --> M["Merge-sorted view of task IDs"]
    H -. "Reads ranking keys" .-> S
```

## Stable IDs and queue consistency

Task IDs stay constant when the vector moves records or the UI changes their presentation order. On deletion, the planner can move the last record into the vacated slot and update one ID-to-slot mapping. The heap stores IDs and tracks their positions, so it can locate an arbitrary open task without scanning its backing vector.

```mermaid
sequenceDiagram
    participant P as Planner
    participant H as Indexed heap
    participant S as Task storage
    P->>H: Remove ID using old ranking keys
    P->>S: Replace task record
    opt Task is still open
        P->>H: Reinsert ID using new ranking keys
    end
```

Undo stores inverse operations and calls the private mutation helpers to maintain both indexes. A completed task is excluded from the heap. Reopening reinserts it under its original ID. IDs are monotonic and are not recycled by undo. Save/load persists task data and the ID counter, then rebuilds the derived indexes on load.

## Complexity

Let **n** be the number of tasks, **k** the number of open tasks, and **s** the number of subjects. Hash table costs assume ordinary average-case lookups. Text copying, comparison, I/O, and rendering can add work proportional to input size.

| Operation | Time | Notes |
| --- | --- | --- |
| Look up a task by ID | Average O(1), worst-case O(n) | Hash table maps ID to vector slot. |
| Read the recommendation | O(1) | Heap root access. The dashboard also scans all n tasks for counters. |
| Heap insertion | Expected amortized O(log k) for nontrivial heaps | Sift-up does O(log k) steps. Vector growth and hash table rehash can make individual insertions more expensive. |
| Remove open task from heap | Expected O(log k) | Position lookup plus sift-up or sift-down. |
| Build heap from open IDs | Expected O(k) | Bottom-up heapify. Loading also parses records and validates subject membership. |
| List all tasks by deadline | Expected O(n log n) | Merge sort on IDs, with O(n) auxiliary space and average O(1) record lookup per comparison. |
| List full priority queue | Expected O(k log k) | Extract from a heap copy using O(k) auxiliary space. |
| Search by title | O(n) task visits plus string matching | No substring index. |
| Push/pop undo entry | Amortized O(1) stack operations | Constructing snapshots and applying inverses have separate costs. Subject rename scans n tasks. |
| Validate a task's subject | O(log s) set comparisons | Subject names are stored in an ordered set. |


## Space and worst-case costs

Task records, the ID index, and the live heap use O(n + k) entries. Subjects add O(s) entries and undo stores O(u) inverse actions for u retained changes, plus the storage for their captured task fields or subject names. The deadline view allocates O(n) auxiliary space and uses O(log n) recursion depth. The full queue view uses O(k) extra space for its copy and output.

A heap update does O(log k) sift steps, each involving task or heap position hash lookups. Under degenerate collisions a planner hash lookup can be O(n) and a heap position lookup O(k). Vector growth and hash rehashing can also make an individual insertion more expensive than its amortized bound. Merge sort performs O(n log n) comparisons even in the worst ordering, but its ID-based comparator can take O(n) per comparison under degenerate collisions.

```mermaid
flowchart LR
    ID["Stable task ID"] --> SLOT["ID to vector slot"]
    ID --> POS["ID to heap position"]
    SLOT --> TASK["Task record"]
    POS --> HEAP["Open-task heap"]
```
