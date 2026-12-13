---
title: "key_matrix"
---

{{< callout type="info">}}
  Header: `key_matrix.h`  
  Since: `20.50.0`  
{{< /callout >}}

## Description

`etl::key_matrix` is a template class for scanning a read/write key matrix (e.g., a keyboard or keypad) with built-in debouncing and optional ghost-key filtering.

It is supplied with a port type that abstracts the hardware interface (reading from and writing to the matrix).

### Core features
- **Scanning**  
	`scan_incremental()` - scans one write line per call ; returns `true` once a full cycle completes.  
	`scan()` - scans the entire matrix in one call, inserting `port.key_matrix_settle()` delays between write-line transitions; returns `true` if any key events were produced.  
- **Debouncing**  
  Internally uses `etl::debounce_multi<key_mask_type, Matrix_Size, Valid_Count, Hold_Count, Repeat_Count>` to track per-key state transitions across the whole matrix as a single bitmask operation.
- **Key states**  
  Each key can be `Invalid`, `Off`, `Pressed`, `Held`, or `Repeating`.
- **Key event queue**  
	Optional, fixed-capacity queue of `key_event`.
	API: `next_key_event()`, `has_key_events()`, `number_of_key_events()`, `clear_key_events()`, `max_number_of_key_events()`.  
	key_event struct holds a key code and state.  
- **Ghost-key filtering**  
  When `Filter_Ghost_Keys` is true, detects columns with 2+ simultaneously active rows and suppresses all keys on that column.
- **Query API**  
	`get_key_state(key)` - current debounced state of a specific key.  
	`get_active_keys()` - bitmask of all currently active (pressed+) keys.  
	`get_changed_keys()` / `clear_changed_keys()` - bitmask of keys that changed since last scan.  
	`matrix_size()`, `max_key()`, `read_size()`, `write_size()` - matrix geometry queries.  
- **Lifecycle**  
	Constructor takes a reference to the hardware port and initialises the first write line.  
	`reset()` resets the write index, debouncer state, and clears the event queue.
	Copying is explicitly disabled.

All matrix state is represented as bitmasks over a single integer type (key_mask_type), making debounce updates and ghost detection efficient bitwise operations rather than per-key loops.  
Use of compile-time dispatch ensures unused features (ghost filtering, event queue) impose zero runtime/code-size cost when disabled.

## Key event generation
**Note**: Event generation timing changes when ghost-key filtering is enabled.  

### Ghost-key filtering disabled
Key state changes are validated and added to the event queue after each incremental scan.

### Ghost-key filtering enabled
Because ghost keys can only be identified and removed after scanning the entire matrix, the event queue is populated only after the final incremental scan completes.

## Key event queue
The key event queue is a simple single threaded type.  
It is expected to be read and cleared within the same thread or interrupt context as the key matrix scan.  
The key event queue can disabled by setting `N_Key_Events` to `0`.

## Typical Use Case
You implement a small port/adaptor class with `key_matrix_read()`, `key_matrix_write()`, and `key_matrix_settle()` methods for your hardware, then repeatedly call `scan()` or `scan_incremental()` in a polling loop, and call `next_key_event()` to get the current set of debounced key events.

## Typical key matrix layout

The key values returned are assigned by `etl::key_matrix` by write-line, then read-line order.  
![Key Matrix](key-matrix.png)

## Maximum key pad size

The size of the key pad is only limited by the maximum unsigned int type on your platform, which affects the types for `key_matrix::read_type`, `key_matrix::write_index_type`, and `key_matrix::key_type`.  

| Type             |                                                                            |
|------------------|----------------------------------------------------------------------------|
|`read_type`       | The value type read from the matrix.                                       |
|`write_index_type`| The value type used to write the *index* of the 'write line' on the matrix.|
|`key_type`        | The key ID value type.                                                     |

**Maximum size**  

The maximum size of the key matrix depends on the largest supported unsigned integer type.  
For most platforms that will be result in either 32 or 64 supported keys.

## States

The keys can use one of four sets of state transitions, dependant on the values of `Valid_Count`, `Hold_Count`, `Repeat_Count`.  
Any state can transition directly to `Off`.

![Key Matrix States](key-matrix-states.png)

## Static asserts

`etl::key_matrix` translates `etl::debounce_multi` states into key event states.
For efficiency, it uses a lookup table to do this.
If the `etl::debounce_multi` states have been modified and are no longer compatible, then it will static assert.

| Other static asserts |                                                         |
|----------------------|---------------------------------------------------------|
|`N_Read > 0`          | The number of read lines must be greater than 0.        | 
|`N_Write > 0`         | The number of write lines must be greater than 0.       |  
|`Valid_Count > 0`     | The valid count must be greater than 0.                 |

## Key matrix port interface
The key matrix interfaces with the hardware through a supplied port object.
It must supply three member functions.
The key matrix expects inactive keys to return `0` and active keys `1`.
If your key matrix hardware is 'active low' then invert the polarity of the bits in these functions.

### key_matrix_write(write_index_type)
```cpp
void key_matrix_write(write_index_type)
```
Selects the matrix write line.  
For `N` write lines the range is `[0, N)`.

### key_matrix_read()
```cpp
read_type key_matrix_read() const
```
Reads the read lines and returns their value.  
For 'N' read lines the value will be in the range `[0, 2<sup>N-1</sup>]`

### key_matrix_settle()
```cpp
void key_matrix_settle()
```
Implement a delay to allow the write lines to settle, if required.  
Called between each write line scan in `bool scan()`.

## key_matrix_traits

This class defines the types, constants, and basic information related to the size of the key matrix.

```cpp
template <size_t N_Read, size_t N_Write>
struct key_matrix_traits
```
**Description**  
Defines the traits dependent on `N_Read` and `N_Write`.

### Types

| Type              | Description                                                          |
|-------------------|----------------------------------------------------------------------|
|`read_type`        | The type that holds the value read from the key matrix.              |
|`write_index_type` | The type that holds a write index that selects the active write line.|
|`key_type`         | The type that holds a key value.                                     |
|`key_state`        | The type defines the states for key in the key matrix.               |
|`key_state_type`   | The type that holds the state of a key in the key matrix.            |
|`key_event`        | The key event that is generated when a key changes state.            |

### Max_Key

```cpp
static ETL_CONSTANT key_type Max_Key
```
**Description**  
The maximum valid key code.  
Equals `(N_Read * N_Write) - 1`.
The range of supported keys is `[0, Max_Key]`.

### write_size()
```cpp
ETL_CONSTEXPR size_t write_size() const
```
**Description**  
Returns `N_Write`.

### read_size()
```cpp
ETL_CONSTEXPR size_t read_size() const
```
**Description**  
Returns `N_Read`.  

### matrix_size()
```cpp
ETL_CONSTEXPR size_t matrix_size() const
```
**Description**  
Returns `N_Read * N_Write`.

### max_key()
```cpp
ETL_CONSTEXPR size_t max_key() const
```
**Description**  
Returns the maximum key ID that can be used with this key matrix (`Max_Key`).  
The range of supported keys is `[0, max_key()]`.

## key_state
The state of a key in the key matrix.  
A nested class of `etl::key_matrix_traits`.

```cpp
class key_state;
```

### States
```
Invalid
Off
Pressed
Held
Repeating
```

---

Defines `type` as the type that can hold a key state value.

## key_event
A key event that is pushed into the key event queue when a key changes state.  
A nested class of `etl::key_matrix_traits`.

```cpp
struct key_event
```

| Type                  | Description                                    |
|-----------------------|------------------------------------------------|
|`key_type  key;`       | The key code of the key that has changed state.|
|`key_state_type state;`| The new state of the key.                      |

## key_matrix
```cpp
template <typename TMatrix_Port, size_t N_Read, size_t N_Write = 1, 
          uint32_t Valid_Count = 1, uint32_t Hold_Count = 0, 
          uint32_t Repeat_Count = 0, size_t N_Key_Events = 0,
          bool Filter_Ghost_Keys = false>
class key_matrix
```
**Description**  
A key matrix decoder.  
Inherits the implementation of `etl::key_matrix_traits`.

---

### Template parameters
| Parameter | Description |
|--------------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
|`TMatrix_Port`      | The type that interfaces with the key matrix hardware. <br> Must implement <br> `void _key_matrix_write(write_index_type)` <br> `read_type key_matrix_read()` <br> `void key_matrix_settle()`.|
|`N_Read`            | The number of read lines in the key matrix.                                                                                                                                                   |
|`N_Write`           | The number of write lines in the key matrix.                                                                                                                                                  |
|`Valid_Count`       | The number of consecutive samples a bit must differ from its previous debounced state before the state changes (>= `1`). <br> Default = `1`.                                                  |
|`Hold_Count`        | The number of samples a bit must remain set (after becoming valid) before the 'held' state is reached. <br> Default = `0`.                                                                    |
|`Repeat_Count`      | Once 'held', a 'repeat' state is generated every `Repeat_Count` samples. <br> Default = `0`.                                                                                                  |
|`N_Key_Events`      | The maximum number of queued key events. <br> Default = `0`.                                                                                                                                  |
|`Filter_Ghost_Keys` | Set `true` for non-diode protected keys to remove ghost keys. <br> Default = `false`                                                                                                          |

A value of `0` for `Hold_Count` or `Repeat_Count` will disable the corresponding functionality.  
A value of `0` for `N_Key_Events` will disable the key event queue.  

## Member types
| Type              |                                                               |
|-------------------|---------------------------------------------------------------|
|`read_type`        | The type that holds the value read from the key matrix        |
|`write_index_type` | The type that holds a write index                             |
|`key_mask_type`    | The type that can map every key to a bit.                     |
|`key_type`         | The type that holds a key value                               |

### key_state
A nested type of `key_matrix`.  
Defined in `etl::key_matrix_traits`.  
[Go to definition](#key_state)

### key_event
A nested type of `key_matrix`.  
Defined in `etl::key_matrix_traits`.  
[Go to definition](#key_event)

## Member constants

### Matrix_Size
Defined in `etl::key_matrix_traits`.  
[Go to definition](#matrix_size)

### Max_Key
Defined in `etl::key_matrix_traits`.  
[Go to definition](#max_key)

## Member functions
### Constructor
```cpp
key_matrix(TMatrix_Port& port_)
```
**Description**  
Constructor.  
Sets the hardware interface object.  
Calls `reset()`.  

### reset()
```cpp
void reset()
```
**Description**  
Resets the key matrix.  
Resets states and state timers and the key event queue.  
Selects write line `0`.  

### scan_incremental()
```cpp
bool scan_incremental()
```
**Description**  
Scans one write line of the key matrix.  
This function must be called repeatedly to scan the whole key matrix.  
- When ghost filtering is **off**, any key events after each incremental scan are pushed to the key event queue.  
  This allows the event queue and `get_changed_keys()` to be interrogated after *each* incremental scan.  
  Call `clear_changed_keys()` after handling any changed keys.
- When ghost filtering is **on**, any key events are pushed to the key event queue after the *final* `scan_incremental()` call.  
  Do **not** call `clear_changed_keys()`.

**Returns**  
`true` if all of the write lines have been processed, otherwise `false`.

### scan()
```cpp
bool scan()
```
**Description**  
Scans the whole key matrix.  
This function will scan all of the write lines and read lines in the key matrix and write events to the queue.

**Returns**  
`true` if any key events have been produced, otherwise `false`.  

### get_key_state(size_t)
```cpp
key_state get_key_state(size_t key) const
```
**Description**  
Returns the current debounced state of the specified key.

### get_active_keys()
```cpp
key_mask_type get_active_keys() const
```
**Description**  
Returns a mask of all currently active keys (state >= Pressed), where a set bit always means 'active'.

### get_changed_keys()
```cpp
key_mask_type get_changed_keys() const
```
**Description**  
Returns a mask of all keys that have changed state since the last scan.

### clear_changed_keys()
```cpp
void clear_changed_keys()
```
**Description**  
Clears the mask of changed keys.  
Usually invoked after calling `get_changed_keys()` after a `scan_incremental()`.

### number_of_key_events()
```cpp
size_t number_of_key_events() const
```
**Description**  
Returns the number of key events that have been queued.  
If the `N_Key_Events` is `0`, then returns `0`.

### has_key_events()
```cpp
bool has_key_events() const
```
**Description**  
Returns `true` if there are key events in the queue.

### next_key_event()
```cpp
key_event next_key_event()
```
**Description**  
Returns the next key event from the queue.  
If the queue is empty, or `N_Key_Events` is `0`, then returns a `key_event` with key = `0` and state = `Invalid`.

### clear_key_events()
```cpp
void clear_key_events()
```
**Description**  
Clears the key event queue.

### max_number_of_key_events()
```cpp
size_t max_number_of_key_events()
```
**Description**  
Returns the maximum number of key events that can be queued.

### invalid_key_event()
```cpp
key_event invalid_key_event()
```
**Description**  
Returns the *invalid* key event.

## Example

You have a 4 write x 3 read matrix of keys.  
The polarity for write outputs and read inputs is active-low.  
The maximum number of events to be queued is 3.  
The key matrix supports *pressed* and *held* functionality, but not *repeating*.  
Keys changes are handled after every incremental scan.  
The matrix does not require anti-ghosting.  

```cpp
#include <stdio.h>

#include "etl/key_matrix.h"

const size_t   N_Read                = 3;
const size_t   N_Write               = 4;
const uint32_t Valid_Count           = 4;
const uint32_t Hold_Count            = 4;
const uint32_t Repeat_Count          = 0;
const size_t   N_Key_Events          = 3;
const bool     Filter_Ghost_Keys_Off = false;

//*************************************************************************
// A port that provides the interface to the key matrix hardware.
//*************************************************************************
struct MatrixPort
{
  using read_type        = etl::key_matrix_traits<N_Read, N_Write>::read_type;
  using write_index_type = etl::key_matrix_traits<N_Read, N_Write>::write_index_type;

  MatrixPort()
  : read_port((uint8_t*)0x100000)
  , write_port((uint8_t*)0x100001)
  {
  }

  //***************************************************************************
  // Write the write index to the key matrix.
  // Active low so invert the value.
  //***************************************************************************
  void key_matrix_write(write_index_type write_index)
  {
    *write_port = static_cast<uint8_t>(~(1U << write_index));
  }

  //***************************************************************************
  // Read a value from the key matrix.
  // Active low, so invert the value.
  //***************************************************************************
  read_type key_matrix_read() const
  {
    return static_cast<read_type>(~(*read_port));
  }

  //***************************************************************************
  // Implements write line settling time.
  //***************************************************************************
  void key_matrix_settle()
  {
    // Add any required settling time here.
  }

  // The matrix IO ports.
  uint8_t* read_port;
  uint8_t* write_port;
};

// The port to interface with the hardware.
MatrixPort matrixPort;

using KeyMatrix = etl::key_matrix<MatrixPort, N_Read, N_Write, Valid_Count, Hold_Count, Repeat_Count, N_Key_Events, Filter_Ghost_Keys_Off>;
using KeyEvent  = KeyMatrix::key_event;
using KeyType   = KeyMatrix::key_type;
using KeyState  = KeyMatrix::key_state;
using KeyMask   = KeyMatrix::key_state;

// The keyboard matrix.
KeyMatrix keyMatrix(matrixPort);

//***************************************************************************
// Function to handle key events.
//***************************************************************************
void HandleKeyEvent(const KeyEvent& keyEvent)
{
  KeyType  key   = keyEvent.key;
  KeyState state = keyEvent.state;

  switch (state.value())
  {
    case KeyState::Off: printf("%d : Off\n", key); break;
    case KeyState::On: printf("%d : On\n", key); break;
    case KeyState::Held: printf("%d : Held\n", key); break;
    case KeyState::Repeating: printf("%d : Repeating\n", key); break;
    default: break;
  }
}

//***************************************************************************
// Function to handle changed keys.
//***************************************************************************
void HandleChangedKeys(KeyMask changed)
{
  printf("Changed : 0x%08x\n", changed);

  // We've handled the changed key mask now.
  keyMatrix.clear_changed_keys();
}

//***************************************************************************
// Called regularly, usually from a timer interrupt.
//***************************************************************************
void KeyScanTick()
{
  if (keyMatrix.scan_incremental())
  {
    KeyMask changed_keys = keyMatrix.get_changed_keys();

    HandleChangedKeys(changed_keys);
    
    while (keyMatrix.has_key_events())
    {
      HandleKeyEvent(keyMatrix.next_key_event());
    }
  }
}
```