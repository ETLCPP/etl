///\file

/******************************************************************************
The MIT License(MIT)

Embedded Template Library.
https://github.com/ETLCPP/etl
https://www.etlcpp.com

Copyright(c) 2026 John Wellbelove

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files(the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and / or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions :

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
******************************************************************************/

#ifndef ETL_KEY_MATRIX_INCLUDED
#define ETL_KEY_MATRIX_INCLUDED

#include "platform.h"
#include "array.h"
#include "binary.h"
#include "debounce_multi.h"
#include "integral_limits.h"
#include "queue.h"
#include "smallest.h"
#include "static_assert.h"

#include <stdint.h>

namespace etl
{
  //***************************************************************************
  /// Traits for the key matrix.
  ///\tparam N_Read  The number of read lines in the key matrix.
  ///\tparam N_Write The number of write lines in the key matrix.
  //***************************************************************************
  template <size_t N_Read, size_t N_Write>
  struct key_matrix_traits
  {
#if ETL_USING_64BIT_TYPES
    ETL_STATIC_ASSERT((N_Read * N_Write) <= etl::integral_limits<uint64_t>::bits, "Key matrix supports a maximum of 64 keys");
#else
    ETL_STATIC_ASSERT((N_Read * N_Write) <= etl::integral_limits<uint32_t>::bits, "Key matrix supports a maximum of 32 keys");
#endif

    // clang-format off
    typedef typename etl::smallest_uint_for_bits<N_Read>::type                   read_type;        ///< The type that holds the value read from the key matrix read lines.
    typedef typename etl::smallest_uint_for_value<N_Write>::type                 write_index_type; ///< The type that holds a write index that selects the active write.
    typedef typename etl::smallest_uint_for_bits<(N_Read * N_Write)>::type       key_mask_type;    ///< The type that can map every key to a bit.
    typedef typename etl::smallest_uint_for_value<(N_Read * N_Write) - 1U>::type key_type;         ///< The type that holds a key value.
    // clang-format on

    static ETL_CONSTANT size_t Matrix_Size = N_Read * N_Write;

    // The maximum valid key code.
    static ETL_CONSTANT key_type Max_Key = static_cast<key_type>(Matrix_Size - 1U);

    //***************************************************************************
    // The state of a key in the key matrix.
    //***************************************************************************
    class key_state
    {
    public:

      typedef uint_least8_t type;

      enum
      {
        Invalid   = 0,
        Off       = 1,
        Pressed   = 2,
        Held      = 3,
        Repeating = 4
      };
    };

    typedef typename key_state::type key_state_type;

    //***************************************************************************
    /// A key event that is pushed into the key event queue when a key changes state.
    //***************************************************************************
    struct key_event
    {
      typedef typename key_matrix_traits::key_type        key_type;
      typedef typename key_matrix_traits::key_state       key_state;
      typedef typename key_matrix_traits::key_state::type key_state_type;

      //***************************************************************************
      /// Returns an invalid key event with key = 0 and state = Invalid.
      //***************************************************************************
      static ETL_CONSTEXPR key_event invalid_key_event()
      {
        return key_event{0, key_state::Invalid};
      }

      //***************************************************************************
      /// Equality operator.
      //***************************************************************************
      friend bool operator==(const key_event& lhs, const key_event& rhs)
      {
        return (lhs.key == rhs.key) && (lhs.state == rhs.state);
      }

      //***************************************************************************
      /// Inequality operator.
      //***************************************************************************
      friend bool operator!=(const key_event& lhs, const key_event& rhs)
      {
        return !(lhs == rhs);
      }

      key_type       key;   // The key code of the key that has changed state.
      key_state_type state; // The new state of the key.
    };

    //***************************************************************************
    /// Returns the number of write lines in the key matrix.
    //***************************************************************************
    ETL_CONSTEXPR size_t write_size() const
    {
      return N_Write;
    }

    //***************************************************************************
    /// Returns the number of read lines in the key matrix.
    //***************************************************************************
    ETL_CONSTEXPR size_t read_size() const
    {
      return N_Read;
    }

    //***************************************************************************
    /// Returns the number of keys in the key matrix.
    //***************************************************************************
    ETL_CONSTEXPR size_t matrix_size() const
    {
      return Matrix_Size;
    }

    //***************************************************************************
    /// Returns the maximum key ID that can be used with this key matrix.
    /// The range of supported keys is [0, max_key_id()].
    //***************************************************************************
    ETL_CONSTEXPR key_type max_key() const
    {
      return Max_Key;
    }

    //***************************************************************************
    /// Returns an invalid key event with key = 0 and state = Invalid.
    //***************************************************************************
    static ETL_CONSTEXPR key_event invalid_key_event()
    {
      return key_event::invalid_key_event();
    }
  };

  template <size_t N_Read, size_t N_Write>
  ETL_CONSTANT size_t key_matrix_traits<N_Read, N_Write>::Matrix_Size;

  template <size_t N_Read, size_t N_Write>
  ETL_CONSTANT typename key_matrix_traits<N_Read, N_Write>::key_type key_matrix_traits<N_Read, N_Write>::Max_Key;

  namespace private_key_matrix
  {
    //***************************************************************************
    /// A key event queue that supports up to N_Key_Events.
    //***************************************************************************
    template <typename TKey_Event, size_t N_Key_Events = 0>
    struct key_event_queue
    {
      typedef TKey_Event key_event;

      //***************************************************************************
      /// Push an event to the queue.
      /// If the queue is full then the event is discarded.
      //***************************************************************************
      void push(const key_event& event)
      {
        queue.push(event);
      }

      //***************************************************************************
      /// Returns true if the queue is full.
      //***************************************************************************
      bool full() const
      {
        return queue.full();
      }

      //***************************************************************************
      /// Returns the number of key events that have been queued.
      //***************************************************************************
      size_t number_of_key_events() const
      {
        return queue.size();
      }

      //***************************************************************************
      /// Returns true if there are key events in the queue.
      //***************************************************************************
      bool has_key_events() const
      {
        return !queue.empty();
      }

      //***************************************************************************
      /// Returns the next key event from the queue.
      /// If the queue is empty then returns a key event with key = 0 and state = Invalid.
      //***************************************************************************
      key_event next_key_event()
      {
        key_event event{0, key_event::key_state::Invalid};

        if (!queue.empty())
        {
          queue.pop_into(event);
        }

        return event;
      }

      //***************************************************************************
      /// Clears the key event queue.
      //***************************************************************************
      void clear_key_events()
      {
        queue.clear();
      }

      // The queue of keys that have been detected in the last complete scan.
      etl::queue<key_event, N_Key_Events> queue;
    };

    //***************************************************************************
    /// A key event queue that supports 0 key events.
    //***************************************************************************
    template <typename TKey_Event>
    struct key_event_queue<TKey_Event, 0>
    {
      typedef TKey_Event key_event;

      //***************************************************************************
      /// Push an event to the queue.
      /// Does nothing, as the queue is disabled.
      //***************************************************************************
      void push(const key_event&)
      {
        // Nothing to do, as there is no queue.
      }

      //***************************************************************************
      /// Returns true, as the queue is disabled.
      //***************************************************************************
      bool full() const
      {
        return true;
      }

      //***************************************************************************
      /// Returns 0, as the queue is disabled.
      //***************************************************************************
      size_t number_of_key_events() const
      {
        return 0U;
      }

      //***************************************************************************
      /// Returns false, as the queue is disabled.
      //***************************************************************************
      bool has_key_events() const
      {
        return false;
      }

      //***************************************************************************
      /// Always returns an invalid key event.
      //***************************************************************************
      key_event next_key_event()
      {
        return key_event{0, key_event::key_state::Invalid};
      }

      //***************************************************************************
      /// Clears the key event queue.
      /// Does nothing, as the queue is disabled.
      //***************************************************************************
      void clear_key_events()
      {
        // Nothing to do, as there is no queue.
      }
    };
  } // namespace private_key_matrix

  // clang-format off
  //******************************************************************************
  // A key matrix driver.
  // \tparam TMatrix_Port      The type that provides the interface to the key matrix hardware.
  // \tparam N_Read            The number of read lines in the key matrix.
  // \tparam N_Write           The number of write lines in the key matrix.
  // \tparam Valid_Count       The number of consecutive samples a bit must differ from its previous debounced state before the state changes (>= 1). Default = 1.
  // \tparam Hold_Count        The number of samples a bit must remain set (after becoming valid) before a 'held' event is generated. 0 = disabled. Default = 0.
  // \tparam Repeat_Count      Once held, a 'repeat' event is generated every Repeat_Count samples. 0 = disabled. Default = 0.
  // \tparam N_Key_Events      The number of keys that may be queued simultaneously (>= 1) Default = 0.
  // \tparam Filter_Ghost_Keys If true, any newly changed keys that are ghosted are suppressed. Default = false.
  //******************************************************************************
  // clang-format on
  template <typename TMatrix_Port, size_t N_Read, size_t N_Write, uint32_t Valid_Count = 1, uint32_t Hold_Count = 0, uint32_t Repeat_Count = 0,
            size_t N_Key_Events = 0, bool Filter_Ghost_Keys = false>
  class key_matrix : public key_matrix_traits<N_Read, N_Write>
  {
  public:

    typedef key_matrix_traits<N_Read, N_Write> traits;

    ETL_STATIC_ASSERT(N_Read > 0, "The number of read lines must be greater than 0.");
    ETL_STATIC_ASSERT(N_Write > 0, "The number of write lines must be greater than 0.");
    ETL_STATIC_ASSERT(Valid_Count > 0, "Valid_Count must be greater than 0.");

    // Import types from key_matrix_traits.
    using typename traits::key_event;
    using typename traits::key_mask_type;
    using typename traits::key_state;
    using typename traits::key_state_type;
    using typename traits::key_type;
    using typename traits::read_type;
    using typename traits::write_index_type;

    // Import constants from key_matrix_traits.
    using traits::Matrix_Size;
    using traits::Max_Key;

    // Import functions from key_matrix_traits.
    using traits::matrix_size;
    using traits::max_key;
    using traits::read_size;
    using traits::write_size;

  private:

    // The key matrix debouncer.
    typedef etl::debounce_multi<key_mask_type, Matrix_Size, Valid_Count, Hold_Count, Repeat_Count> debouncer_type;

  public:

    //***************************************************************************
    /// Constructor.
    ///\param port_ The port that provides the interface to the key matrix hardware.
    //***************************************************************************
    key_matrix(TMatrix_Port& port_)
      : port(port_)
      , write_index(0)
    {
      port.key_matrix_write(write_index);
    }

    //***************************************************************************
    /// Reset the key matrix.
    /// This will reset the debouncer and clear the key event queue.
    /// Selects the first write line in the key matrix.
    //***************************************************************************
    void reset()
    {
      write_index = 0;

      port.key_matrix_write(write_index);

      debouncer.reset();

      key_event_queue.clear_key_events();
    }

    //***************************************************************************
    /// Scans one write line of the key matrix.
    /// This function must be called repeatedly to scan the whole key matrix.
    /// Returns 'true' if all of the keys have been processed, otherwise 'false'.
    //***************************************************************************
    bool scan_incremental()
    {
      const size_t write_offset = write_index * N_Read;

      // Read the output from the key matrix.
      key_mask_type read_value = key_matrix_read();

      // Set up the next write line in the key matrix.
      ++write_index;

      if (write_index == N_Write)
      {
        write_index = 0;
      }

      port.key_matrix_write(write_index);

      // Update the debouncer for this write line.
      debouncer.update_incremental(read_value, write_offset, N_Read);

      // Dispatch on Filter_Ghost_Keys, so that only the
      // branch that is actually selected gets instantiated, which keeps
      // filter_ghost_key_changes() from being compiled when it is not required.
      resolve_changed_keys<Filter_Ghost_Keys>(write_offset);

      // Return true if all of the write lines have been processed, otherwise false.
      return (write_index == 0);
    }

  private:

    //***************************************************************************
    /// Called when Filter_Ghost_Keys is true.
    /// Only instantiated if Filter_Ghost_Keys == true.
    //***************************************************************************
    template <bool Filter_Ghosts>
    typename etl::enable_if<Filter_Ghosts, void>::type resolve_changed_keys(size_t /*write_offset*/)
    {
      if (write_index == 0)
      {
        // The full scan cycle is complete, so it's safe to resolve ghosting and push events.
        resolve_key_events(filter_ghost_key_changes());
      }
    }

    //***************************************************************************
    /// Called when Filter_Ghost_Keys is false.
    /// Only instantiated if Filter_Ghost_Keys == false.
    //***************************************************************************
    template <bool Filter_Ghosts>
    typename etl::enable_if<!Filter_Ghosts, void>::type resolve_changed_keys(size_t write_offset)
    {
      // Update the newly changed keys for this write line.
      resolve_key_events(get_changed_keys(write_offset));
    }

  public:

    //***************************************************************************
    /// Scans the whole key matrix.
    /// This function will scan all of the write lines and read lines in the key matrix.
    /// Returns 'true' if any key events have been produced, otherwise 'false'.
    //***************************************************************************
    bool scan()
    {
      write_index = 0;

      while (!scan_incremental())
      {
        // Allow the write line to settle before reading the output from the key matrix.
        port.key_matrix_settle();
      }

      return has_key_events();
    }

    //***************************************************************************
    /// Returns the current state of a key.
    ///\param key The key code of the key to query.
    //***************************************************************************
    key_state_type get_key_state(size_t key) const
    {
      return translate_key_state(debouncer.get_state(key));
    }

    //***************************************************************************
    /// Returns a mask of all currently active keys (state >= Pressed), where a set bit always means 'active'.
    ///\return A mask of all currently active keys.
    //***************************************************************************
    key_mask_type get_active_keys() const
    {
      return debouncer.get_active();
    }

    //***************************************************************************
    /// Returns a mask of all keys that have changed state since the last scan.
    ///\return A mask of all keys that have changed state since the last scan.
    //***************************************************************************
    key_mask_type get_changed_keys() const
    {
      return debouncer.get_changed();
    }

    //***************************************************************************
    /// Clears the mask of all keys that have changed state since the last scan.
    //***************************************************************************
    void clear_changed_keys()
    {
      debouncer.clear_changed();
    }

    //***************************************************************************
    /// Returns the number of key events that have been queued.
    //***************************************************************************
    size_t number_of_key_events() const
    {
      return key_event_queue.number_of_key_events();
    }

    //***************************************************************************
    /// Returns true if there are key events in the queue.
    //***************************************************************************
    bool has_key_events() const
    {
      return key_event_queue.has_key_events();
    }

    //***************************************************************************
    /// Returns the next key event from the queue.
    //***************************************************************************
    key_event next_key_event()
    {
      return key_event_queue.next_key_event();
    }

    //***************************************************************************
    /// Clears the key event queue.
    //***************************************************************************
    void clear_key_events()
    {
      key_event_queue.clear_key_events();
    }

    //***************************************************************************
    /// Returns the maximum number of key events that can be queued.
    //***************************************************************************
    ETL_CONSTEXPR size_t max_number_of_key_events() const
    {
      return N_Key_Events;
    }

  private:

    //***************************************************************************
    /// Reads the key matrix and shifts the result to the correct position for this write line.
    //***************************************************************************
    key_mask_type key_matrix_read() const
    {
      const int position = write_index * N_Read;

      return static_cast<key_mask_type>(static_cast<key_mask_type>(port.key_matrix_read()) << position);
    }

    //***************************************************************************
    /// Get the keys changed in this cycle.
    //***************************************************************************
    key_mask_type get_changed_keys(size_t position) const
    {
      const key_mask_type mask = etl::make_mask<key_mask_type>(position, N_Read);

      return static_cast<key_mask_type>(debouncer.get_changed() & mask);
    }

    //***************************************************************************
    /// Returns a mask based on the position and the number of read lines.
    //***************************************************************************
    key_mask_type get_read_mask(size_t position)
    {
      return etl::make_mask<key_mask_type>(position, N_Read);
    }

    //***************************************************************************
    // Any column with 2+ simultaneously active rows is treated as fully untrustworthy.
    // All of its active keys are suppressed, rather than attempting to determine which
    // individual keys might still be safely accepted.
    /// Must only be called once every write has been updated for this cycle.
    /// Called if Filter_Ghost_Keys is true.
    //***************************************************************************
    key_mask_type filter_ghost_key_changes()
    {
      const key_mask_type active = debouncer.get_active();

      if (!has_multiple_set_bits(active))
      {
        return debouncer.get_changed();
      }

      key_mask_type ghost_mask = 0;
      key_mask_type mask       = get_read_mask(0);

      // Any column with 2+ simultaneously active rows is treated as fully untrustworthy.
      // All of its active keys are suppressed, rather than attempting to determine which
      // individual keys might still be safely accepted.
      for (write_index_type wi = 0; wi < N_Write; ++wi)
      {
        const key_mask_type active_line = static_cast<key_mask_type>(active & mask);

        if (has_multiple_set_bits(active_line))
        {
          ghost_mask = static_cast<key_mask_type>(ghost_mask | active_line);
        }

        if (N_Write > 1)
        {
          mask <<= N_Read;
        }
      }

      debouncer.clear(ghost_mask);

      return static_cast<key_mask_type>(debouncer.get_changed() & ~ghost_mask);
    }

    //***************************************************************************
    /// Pushes any newly changed keys into the key event queue.
    //***************************************************************************
    void resolve_key_events(key_mask_type changed)
    {
      if (changed == 0)
      {
        return;
      }

      // Push all of the changed keys into the key event queue.
      while ((changed != 0) && !key_event_queue.full())
      {
        key_type       key   = static_cast<key_type>(etl::count_trailing_zeros(changed));
        key_state_type state = translate_key_state(debouncer.get_state(key));

        key_event_queue.push(key_event{key, state});

        changed = etl::clear_lowest_set_bit(changed);
      }
    }

    //***************************************************************************
    /// Translate from debouncer bit_state to key_state
    //***************************************************************************
    key_state_type translate_key_state(typename debouncer_type::bit_state::type state) const
    {
      // clang-format off
      // Check that the debouncer bit_state values are still compatible with the key_state values.
      ETL_STATIC_ASSERT((debouncer_type::bit_state::Off       == 0) &&
                        (debouncer_type::bit_state::On        == 1) &&
                        (debouncer_type::bit_state::Held      == 2) &&
                        (debouncer_type::bit_state::Repeating == 3),
                        "Debouncer bit_state values are not compatible");
      // clang-format on

      static ETL_CONSTANT key_state_type state_translation[] = {
        key_state::Off,       // debouncer_type::bit_state::Off
        key_state::Pressed,   // debouncer_type::bit_state::On
        key_state::Held,      // debouncer_type::bit_state::Held
        key_state::Repeating, // debouncer_type::bit_state::Repeating
      };

      return key_state_type(state_translation[state]);
    }

    // Disable copy construction and assignment.
    key_matrix(const key_matrix&) ETL_DELETE;
    key_matrix& operator=(const key_matrix&) ETL_DELETE;

    // The port that provides the interface to the key matrix hardware.
    TMatrix_Port& port;

    // The queue of keys that have been detected in the last complete scan.
    private_key_matrix::key_event_queue<key_event, N_Key_Events> key_event_queue;

    // The debouncer for all keys in matrix.
    debouncer_type debouncer;

    // The index of the write line that is currently being processed.
    write_index_type write_index;
  };
} // namespace etl

#endif
