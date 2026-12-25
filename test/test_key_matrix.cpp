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

#include "unit_test_framework.h"

#include "etl/key_matrix.h"

#include <algorithm>
#include <array>
#include <vector>

namespace
{
  const size_t   N_Read                = 3;
  const size_t   N_Write               = 4;
  const size_t   N_Key_Events          = 12;
  const uint32_t Valid_Count           = 4;
  const uint32_t Hold_Count            = 4;
  const uint32_t Repeat_Count          = 4;
  const bool     Filter_Ghost_Keys_On  = true;
  const bool     Filter_Ghost_Keys_Off = false;

  //*************************************************************************
  /// A port that provides the interface to the simulated key matrix hardware.
  //*************************************************************************
  struct MatrixPort
  {
    using read_type        = etl::key_matrix_traits<N_Read, N_Write>::read_type;
    using write_index_type = etl::key_matrix_traits<N_Read, N_Write>::write_index_type;

    //***************************************************************************
    /// Constructor.
    //***************************************************************************
    MatrixPort()
      : read_channels()
      , write_index(0)
    {
    }

    //***************************************************************************
    /// Set the write an index to the key matrix.
    //***************************************************************************
    void key_matrix_write(write_index_type write_index_)
    {
      write_index = write_index_;
    }

    //***************************************************************************
    /// Read a value from the key matrix.
    //***************************************************************************
    read_type key_matrix_read() const
    {
      return read_channels[write_index];
    }

    //***************************************************************************
    /// Write index settling time;
    //***************************************************************************
    void key_matrix_settle()
    {
      // No settling time required.
    }

    const read_type Read_Inactive = 0;

    // The following are used to simulate the key pad in the unit tests.
    volatile read_type        read_channels[N_Write];
    volatile write_index_type write_index;
  };

  //*************************************************************************
  /// A port with a single write line and N read lines.
  //*************************************************************************
  template <size_t N_Read_Lines>
  struct SingleWriteLinePort
  {
    typedef typename etl::key_matrix_traits<N_Read_Lines, 1>::read_type        read_type;
    typedef typename etl::key_matrix_traits<N_Read_Lines, 1>::write_index_type write_index_type;

    SingleWriteLinePort()
      : read_lines(0)
    {
    }

    void      key_matrix_write(write_index_type) {}
    read_type key_matrix_read() const
    {
      return read_lines;
    }
    void key_matrix_settle() {}

    read_type read_lines;
  };

  //*************************************************************************
  // A key pad base class for testing.
  // N_Read            = 3
  // N_Write           = 4
  // Valid_Count       = 4
  // Hold_Count        = 4
  // Repeat_Count      = 4
  // N_Key_Events      = 12
  // Filter_Ghost_Keys = Filter_Ghost_Keys_On/Filter_Ghost_Keys_Off
  //*************************************************************************
  using key_pad_base_no_ghost_check =
    etl::key_matrix<MatrixPort, N_Read, N_Write, Valid_Count, Hold_Count, Repeat_Count, N_Key_Events, Filter_Ghost_Keys_Off>;

  using key_pad_base_ghost_check =
    etl::key_matrix<MatrixPort, N_Read, N_Write, Valid_Count, Hold_Count, Repeat_Count, N_Key_Events, Filter_Ghost_Keys_On>;

  using key_pad_base_no_event_queue = etl::key_matrix<MatrixPort, N_Read, N_Write, Valid_Count, Hold_Count, Repeat_Count, 0, Filter_Ghost_Keys_On>;

  using key_pad_base_no_key_event_queue =
    etl::key_matrix<MatrixPort, N_Read, N_Write, Valid_Count, Hold_Count, Repeat_Count, 0, Filter_Ghost_Keys_Off>;

  //*************************************************************************
  // A simple key pad implementation for testing.
  //*************************************************************************
  template <typename TKeyPad>
  class KeyPad : public TKeyPad
  {
  public:

    using read_type        = typename TKeyPad::read_type;
    using write_index_type = typename TKeyPad::write_index_type;
    using key_type         = typename TKeyPad::key_type;

    //*********************************
    struct key_info
    {
      key_type id;
      size_t   write_index;
      size_t   read_index;
    };

    //*********************************
    KeyPad()
      : TKeyPad(port)
    {
    }

    //*********************************
    // Reset the key pad to its initial state.
    void set_all_keys_off()
    {
      std::fill(std::begin(port.read_channels), std::end(port.read_channels), Read_Inactive); // All keys are inactive (low)
    }

    //*********************************
    // Set a specific key to active (low) state.
    void set_key_on(const key_info& key)
    {
      port.read_channels[key.write_index] |= (1 << key.read_index); // Set the key to active (high)
    }

    //*********************************
    // Set a specific key to inactive (high) state.
    void set_key_off(const key_info& key)
    {
      port.read_channels[key.write_index] &= ~(1 << key.read_index); // Set the key to inactive (low)
    }

    //*********************************
    // Set a specific key to a state.
    void set_key(const key_info& key, bool pressed)
    {
      if (pressed)
      {
        set_key_on(key);
      }
      else
      {
        set_key_off(key);
      }
    }

    //*********************************
    // A list of key positions indexed as write_index/read_index.
    std::array<key_info, N_Read * N_Write> key_positions = {
      {{0, 0, 0}, {1, 0, 1}, {2, 0, 2}, {3, 1, 0}, {4, 1, 1}, {5, 1, 2}, {6, 2, 0}, {7, 2, 1}, {8, 2, 2}, {9, 3, 0}, {10, 3, 1}, {11, 3, 2}}};

    key_info& Key0  = key_positions[0];  // Column 0, Row 0
    key_info& Key1  = key_positions[1];  // Column 1, Row 0
    key_info& Key2  = key_positions[2];  // Column 2, Row 0
    key_info& Key3  = key_positions[3];  // Column 3, Row 0
    key_info& Key4  = key_positions[4];  // Column 0, Row 1
    key_info& Key5  = key_positions[5];  // Column 1, Row 1
    key_info& Key6  = key_positions[6];  // Column 2, Row 1
    key_info& Key7  = key_positions[7];  // Column 3, Row 1
    key_info& Key8  = key_positions[8];  // Column 0, Row 2
    key_info& Key9  = key_positions[9];  // Column 1, Row 2
    key_info& Key10 = key_positions[10]; // Column 2, Row 2
    key_info& Key11 = key_positions[11]; // Column 3, Row 2

    const read_type Read_Inactive = 0; // All read_channels are inactive (high) when no keys are pressed.

    MatrixPort port;
  };

  using key_pad_no_ghost_check       = KeyPad<key_pad_base_no_ghost_check>;
  using key_pad_ghost_check          = KeyPad<key_pad_base_ghost_check>;
  using key_pad_ghost_no_event_queue = KeyPad<key_pad_base_no_event_queue>;
  using key_pad_no_event_queue       = KeyPad<key_pad_base_no_key_event_queue>;

  //*********************************
  struct key_output
  {
    size_t                                         number_of_key_events;
    std::vector<key_pad_no_ghost_check::key_event> key_events;
  };

  SUITE(test_key_matrix_active_high)
  {
    //*************************************************************************
    TEST(test_key_matrix_status)
    {
      key_pad_no_ghost_check pad;

      CHECK_EQUAL(N_Read, pad.read_size());
      CHECK_EQUAL(N_Write, pad.write_size());
      CHECK_EQUAL(N_Read * N_Write, pad.matrix_size());
      CHECK_EQUAL(N_Key_Events, pad.max_number_of_key_events());
      CHECK_EQUAL(0, pad.number_of_key_events());
      CHECK_EQUAL(false, pad.has_key_events());
      CHECK_TRUE(key_pad_no_ghost_check::key_state::Invalid == pad.next_key_event().state);
    }

    //*************************************************************************
    TEST(test_key_matrix_reset_with_event_queue)
    {
      key_pad_no_ghost_check pad;

      pad.set_all_keys_off();
      pad.set_key_on(pad.Key0);
      pad.set_key_on(pad.Key1);
      pad.set_key_on(pad.Key2);
      pad.set_key_on(pad.Key3);
      pad.set_key_on(pad.Key4);
      pad.set_key_on(pad.Key5);
      pad.set_key_on(pad.Key6);
      pad.set_key_on(pad.Key7);
      pad.set_key_on(pad.Key8);
      pad.set_key_on(pad.Key9);
      pad.set_key_on(pad.Key10);
      pad.set_key_on(pad.Key11);

      for (size_t i = 0; i < Valid_Count; ++i)
      {
        pad.scan();
      }

      CHECK_EQUAL(N_Key_Events, pad.number_of_key_events());
      CHECK_EQUAL(0x0FFF, pad.get_active_keys());
      CHECK_EQUAL(0x0FFF, pad.get_changed_keys());

      pad.reset();

      CHECK_EQUAL(0, pad.number_of_key_events());
      CHECK_EQUAL(0x0000, pad.get_active_keys());
      CHECK_EQUAL(0x0000, pad.get_changed_keys());
    }

    //*************************************************************************
    TEST(test_key_matrix_reset_with_no_event_queue)
    {
      key_pad_no_event_queue pad;

      pad.set_all_keys_off();
      pad.set_key_on(pad.Key0);
      pad.set_key_on(pad.Key1);
      pad.set_key_on(pad.Key2);
      pad.set_key_on(pad.Key3);
      pad.set_key_on(pad.Key4);
      pad.set_key_on(pad.Key5);
      pad.set_key_on(pad.Key6);
      pad.set_key_on(pad.Key7);
      pad.set_key_on(pad.Key8);
      pad.set_key_on(pad.Key9);
      pad.set_key_on(pad.Key10);
      pad.set_key_on(pad.Key11);

      for (size_t i = 0; i < Valid_Count; ++i)
      {
        pad.scan();
      }

      CHECK_EQUAL(0, pad.number_of_key_events());
      CHECK_EQUAL(0x0FFF, pad.get_active_keys());
      CHECK_EQUAL(0x0FFF, pad.get_changed_keys());

      pad.reset();

      CHECK_EQUAL(0, pad.number_of_key_events());
      CHECK_EQUAL(0x0000, pad.get_active_keys());
      CHECK_EQUAL(0x0000, pad.get_changed_keys());
    }

    //*************************************************************************
    TEST(test_key_matrix_one_key_pressed_at_a_time)
    {
      key_pad_no_ghost_check pad;

      using key_event = key_pad_no_ghost_check::key_event;
      using key_state = key_pad_no_ghost_check::key_state;

      key_event event = key_event::invalid_key_event();

      using key_info = key_pad_no_ghost_check::key_info;

      std::array<std::pair<key_info, key_info>, 12> inputs = {
        std::make_pair(pad.Key0, pad.Key0), std::make_pair(pad.Key0, pad.Key1),  std::make_pair(pad.Key1, pad.Key2),
        std::make_pair(pad.Key2, pad.Key3), std::make_pair(pad.Key3, pad.Key4),  std::make_pair(pad.Key4, pad.Key5),
        std::make_pair(pad.Key5, pad.Key6), std::make_pair(pad.Key6, pad.Key7),  std::make_pair(pad.Key7, pad.Key8),
        std::make_pair(pad.Key8, pad.Key9), std::make_pair(pad.Key9, pad.Key10), std::make_pair(pad.Key10, pad.Key11)};

      std::array<key_output, 12> expected = {key_output{1, {key_event(0, key_state::Pressed), key_event(0, key_state::Invalid)}},
                                             key_output{2, {key_event(0, key_state::Off), key_event(1, key_state::Pressed)}},
                                             key_output{2, {key_event(1, key_state::Off), key_event(2, key_state::Pressed)}},
                                             key_output{2, {key_event(2, key_state::Off), key_event(3, key_state::Pressed)}},
                                             key_output{2, {key_event(3, key_state::Off), key_event(4, key_state::Pressed)}},
                                             key_output{2, {key_event(4, key_state::Off), key_event(5, key_state::Pressed)}},
                                             key_output{2, {key_event(5, key_state::Off), key_event(6, key_state::Pressed)}},
                                             key_output{2, {key_event(6, key_state::Off), key_event(7, key_state::Pressed)}},
                                             key_output{2, {key_event(7, key_state::Off), key_event(8, key_state::Pressed)}},
                                             key_output{2, {key_event(8, key_state::Off), key_event(9, key_state::Pressed)}},
                                             key_output{2, {key_event(9, key_state::Off), key_event(10, key_state::Pressed)}},
                                             key_output{2, {key_event(10, key_state::Off), key_event(11, key_state::Pressed)}}};

      pad.set_all_keys_off();

      for (size_t i = 0; i < inputs.size(); ++i)
      {
        pad.set_key_off(inputs[i].first);
        pad.set_key_on(inputs[i].second);

        for (size_t j = 0; j < Valid_Count; ++j)
        {
          pad.scan();
        }

        CHECK_EQUAL(expected[i].number_of_key_events, pad.number_of_key_events());

        event = pad.next_key_event();
        CHECK_EQUAL(int(expected[i].key_events[0].key), int(event.key));
        CHECK_EQUAL(int(expected[i].key_events[0].state), int(event.state));

        event = pad.next_key_event();
        CHECK_EQUAL(int(expected[i].key_events[1].key), int(event.key));
        CHECK_EQUAL(int(expected[i].key_events[1].state), int(event.state));

        pad.clear_key_events();
      }
    }

    //*************************************************************************
    TEST(test_key_matrix_all_keys_pressed_check_state_changes)
    {
      key_pad_no_ghost_check pad;

      using key_event = key_pad_no_ghost_check::key_event;

      //*******************************
      // Simulate pressing all keys on the key pad.
      //*******************************
      pad.set_all_keys_off();
      pad.set_key_on(pad.Key0);
      pad.set_key_on(pad.Key1);
      pad.set_key_on(pad.Key2);
      pad.set_key_on(pad.Key3);
      pad.set_key_on(pad.Key4);
      pad.set_key_on(pad.Key5);
      pad.set_key_on(pad.Key6);
      pad.set_key_on(pad.Key7);
      pad.set_key_on(pad.Key8);
      pad.set_key_on(pad.Key9);
      pad.set_key_on(pad.Key10);
      pad.set_key_on(pad.Key11);

      bool key_events_pending = false;

      for (size_t i = 0; i < Valid_Count; ++i)
      {
        key_events_pending = pad.scan();
      }

      CHECK_TRUE(key_events_pending);

      std::vector<key_event> key_event_list;

      while (pad.has_key_events())
      {
        key_event_list.push_back(pad.next_key_event());
      }

      std::sort(key_event_list.begin(), key_event_list.end(), [](const key_event& a, const key_event& b) { return a.key < b.key; });

      CHECK_EQUAL(12, key_event_list.size());

      CHECK_EQUAL(0, (int)key_event_list[0].key);   // Key0
      CHECK_EQUAL(1, (int)key_event_list[1].key);   // Key1
      CHECK_EQUAL(2, (int)key_event_list[2].key);   // Key2
      CHECK_EQUAL(3, (int)key_event_list[3].key);   // Key3
      CHECK_EQUAL(4, (int)key_event_list[4].key);   // Key4
      CHECK_EQUAL(5, (int)key_event_list[5].key);   // Key5
      CHECK_EQUAL(6, (int)key_event_list[6].key);   // Key6
      CHECK_EQUAL(7, (int)key_event_list[7].key);   // Key7
      CHECK_EQUAL(8, (int)key_event_list[8].key);   // Key8
      CHECK_EQUAL(9, (int)key_event_list[9].key);   // Key9
      CHECK_EQUAL(10, (int)key_event_list[10].key); // Key10
      CHECK_EQUAL(11, (int)key_event_list[11].key); // Key11

      CHECK_EQUAL(key_event::key_state::Pressed, key_event_list[0].state);  // Key0
      CHECK_EQUAL(key_event::key_state::Pressed, key_event_list[1].state);  // Key1
      CHECK_EQUAL(key_event::key_state::Pressed, key_event_list[2].state);  // Key2
      CHECK_EQUAL(key_event::key_state::Pressed, key_event_list[3].state);  // Key3
      CHECK_EQUAL(key_event::key_state::Pressed, key_event_list[4].state);  // Key4
      CHECK_EQUAL(key_event::key_state::Pressed, key_event_list[5].state);  // Key5
      CHECK_EQUAL(key_event::key_state::Pressed, key_event_list[6].state);  // Key6
      CHECK_EQUAL(key_event::key_state::Pressed, key_event_list[7].state);  // Key7
      CHECK_EQUAL(key_event::key_state::Pressed, key_event_list[8].state);  // Key8
      CHECK_EQUAL(key_event::key_state::Pressed, key_event_list[9].state);  // Key9
      CHECK_EQUAL(key_event::key_state::Pressed, key_event_list[10].state); // Key10
      CHECK_EQUAL(key_event::key_state::Pressed, key_event_list[11].state); // Key11

      //*******************************
      // Simulate holding down Key0 for Hold_Count scans, then check that it is reported as Held.
      // All of the other keys are released, so they should be reported as Off.
      //*******************************
      pad.set_all_keys_off();
      pad.set_key_on(pad.Key0);
      key_event_list.clear();

      for (size_t i = 0; i < Hold_Count; ++i)
      {
        pad.scan();
      }

      while (pad.has_key_events())
      {
        key_event_list.push_back(pad.next_key_event());
      }

      std::sort(key_event_list.begin(), key_event_list.end(),
                [](const key_pad_no_ghost_check::key_event& a, const key_pad_no_ghost_check::key_event& b) { return a.key < b.key; });

      CHECK_EQUAL(12, key_event_list.size());

      CHECK_EQUAL(0, key_event_list[0].key);   // Key0
      CHECK_EQUAL(1, key_event_list[1].key);   // Key1
      CHECK_EQUAL(2, key_event_list[2].key);   // Key2
      CHECK_EQUAL(3, key_event_list[3].key);   // Key3
      CHECK_EQUAL(4, key_event_list[4].key);   // Key4
      CHECK_EQUAL(5, key_event_list[5].key);   // Key5
      CHECK_EQUAL(6, key_event_list[6].key);   // Key6
      CHECK_EQUAL(7, key_event_list[7].key);   // Key7
      CHECK_EQUAL(8, key_event_list[8].key);   // Key8
      CHECK_EQUAL(9, key_event_list[9].key);   // Key9
      CHECK_EQUAL(10, key_event_list[10].key); // Key10
      CHECK_EQUAL(11, key_event_list[11].key); // Key11

      CHECK_EQUAL(key_event::key_state::Held, (int)key_event_list[0].state); // Key0
      CHECK_EQUAL(key_event::key_state::Off, (int)key_event_list[1].state);  // Key1
      CHECK_EQUAL(key_event::key_state::Off, (int)key_event_list[2].state);  // Key2
      CHECK_EQUAL(key_event::key_state::Off, (int)key_event_list[3].state);  // Key3
      CHECK_EQUAL(key_event::key_state::Off, (int)key_event_list[4].state);  // Key4
      CHECK_EQUAL(key_event::key_state::Off, (int)key_event_list[5].state);  // Key5
      CHECK_EQUAL(key_event::key_state::Off, (int)key_event_list[6].state);  // Key6
      CHECK_EQUAL(key_event::key_state::Off, (int)key_event_list[7].state);  // Key7
      CHECK_EQUAL(key_event::key_state::Off, (int)key_event_list[8].state);  // Key8
      CHECK_EQUAL(key_event::key_state::Off, (int)key_event_list[9].state);  // Key10
      CHECK_EQUAL(key_event::key_state::Off, (int)key_event_list[10].state); // Key11
      CHECK_EQUAL(key_event::key_state::Off, (int)key_event_list[11].state); // Key12

      //*******************************
      // Simulate holding down Key0 for Repeat_Count scans, then check that it is reported as Repeating.
      //*******************************
      key_event_list.clear();

      for (size_t i = 0; i < Repeat_Count; ++i)
      {
        pad.scan();
      }

      while (pad.has_key_events())
      {
        key_event_list.push_back(pad.next_key_event());
      }

      std::sort(key_event_list.begin(), key_event_list.end(),
                [](const key_pad_no_ghost_check::key_event& a, const key_pad_no_ghost_check::key_event& b) { return a.key < b.key; });

      CHECK_EQUAL(1, key_event_list.size());
      CHECK_EQUAL(0, key_event_list[0].key);                                 // Key0
      CHECK_EQUAL(key_event::key_state::Repeating, key_event_list[0].state); // Key0

      //*******************************
      // Simulate releasing Key0, then check that it is reported as Off.
      //*******************************
      key_event_list.clear();

      pad.set_all_keys_off();

      for (size_t i = 0; i < Hold_Count; ++i)
      {
        pad.scan();
      }

      while (pad.has_key_events())
      {
        key_event_list.push_back(pad.next_key_event());
      }

      std::sort(key_event_list.begin(), key_event_list.end(),
                [](const key_pad_no_ghost_check::key_event& a, const key_pad_no_ghost_check::key_event& b) { return a.key < b.key; });

      CHECK_EQUAL(1, key_event_list.size());
      CHECK_EQUAL(0, key_event_list[0].key);                           // Key0
      CHECK_EQUAL(key_event::key_state::Off, key_event_list[0].state); // Key0

      key_event_list.clear();
    }

    //*************************************************************************
    TEST(test_key_matrix_overlapping_key_presses)
    {
      using key_event      = key_pad_no_ghost_check::key_event;
      using key_state      = key_event::key_state;
      using key_state_type = key_event::key_state::type;

      std::vector<key_event> key_event_list;

      const size_t Steps = 23;

      // The state of the key inputs at each step.
      //                         Step: 0  1  2  3  4  5  6  7  8  9 10 11 12 13 14 15 16 17 18 19 20 21 22
      std::array<char, Steps> key0  = {0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0}; // Held + 2 x Repeating
      std::array<char, Steps> key1  = {0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0}; // Held + 2 x Repeating
      std::array<char, Steps> key2  = {0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
      std::array<char, Steps> key3  = {0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0}; // Held
      std::array<char, Steps> key4  = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
      std::array<char, Steps> key5  = {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
      std::array<char, Steps> key6  = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
      std::array<char, Steps> key7  = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0}; // Held
      std::array<char, Steps> key8  = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0};
      std::array<char, Steps> key9  = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0}; // Held
      std::array<char, Steps> key10 = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0};
      std::array<char, Steps> key11 = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0};

      // The number of expected buffered key events at each step.
      //                                      Step: 0  1  2  3  4  5  6  7  8  9 10 11 12 13 14 15 16 17 18 19 20 21 22
      std::array<size_t, Steps> expected_key_events = {0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 2, 3, 2, 2, 1, 2};

      // The expected key states at each step.
      std::array<key_state_type, Steps> key0_expected = {
        key_state::Off,       key_state::Off,       key_state::Off,       key_state::Off,       key_state::Off,       key_state::Off,
        key_state::Off,       key_state::Pressed,   key_state::Pressed,   key_state::Pressed,   key_state::Pressed,   key_state::Held,
        key_state::Held,      key_state::Held,      key_state::Held,      key_state::Repeating, key_state::Repeating, key_state::Repeating,
        key_state::Repeating, key_state::Repeating, key_state::Repeating, key_state::Repeating, key_state::Repeating};

      std::array<key_state_type, Steps> key1_expected = {
        key_state::Off,       key_state::Off,       key_state::Off,       key_state::Off,       key_state::Off,       key_state::Off,
        key_state::Off,       key_state::Off,       key_state::Pressed,   key_state::Pressed,   key_state::Pressed,   key_state::Pressed,
        key_state::Held,      key_state::Held,      key_state::Held,      key_state::Held,      key_state::Repeating, key_state::Repeating,
        key_state::Repeating, key_state::Repeating, key_state::Repeating, key_state::Repeating, key_state::Repeating};

      std::array<key_state_type, Steps> key2_expected = {
        key_state::Off,     key_state::Off, key_state::Off, key_state::Off,     key_state::Off,     key_state::Off,
        key_state::Off,     key_state::Off, key_state::Off, key_state::Pressed, key_state::Pressed, key_state::Pressed,
        key_state::Pressed, key_state::Off, key_state::Off, key_state::Off,     key_state::Off,     key_state::Off,
        key_state::Off,     key_state::Off, key_state::Off, key_state::Off,     key_state::Off};

      std::array<key_state_type, Steps> key3_expected = {
        key_state::Off,     key_state::Off,     key_state::Off,  key_state::Off,  key_state::Off,     key_state::Off,
        key_state::Off,     key_state::Off,     key_state::Off,  key_state::Off,  key_state::Pressed, key_state::Pressed,
        key_state::Pressed, key_state::Pressed, key_state::Held, key_state::Held, key_state::Held,    key_state::Held,
        key_state::Off,     key_state::Off,     key_state::Off,  key_state::Off,  key_state::Off};

      std::array<key_state_type, Steps> key4_expected = {
        key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off, key_state::Off, key_state::Off,
        key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off, key_state::Off, key_state::Pressed,
        key_state::Pressed, key_state::Pressed, key_state::Pressed, key_state::Off, key_state::Off, key_state::Off,
        key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off, key_state::Off};

      std::array<key_state_type, Steps> key5_expected = {
        key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off, key_state::Off,
        key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off, key_state::Off,
        key_state::Pressed, key_state::Pressed, key_state::Pressed, key_state::Pressed, key_state::Off, key_state::Off,
        key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off};

      std::array<key_state_type, Steps> key6_expected = {
        key_state::Off, key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off,
        key_state::Off, key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off,
        key_state::Off, key_state::Pressed, key_state::Pressed, key_state::Pressed, key_state::Pressed, key_state::Off,
        key_state::Off, key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off};

      std::array<key_state_type, Steps> key7_expected = {
        key_state::Off,  key_state::Off,  key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off,
        key_state::Off,  key_state::Off,  key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off,
        key_state::Off,  key_state::Off,  key_state::Pressed, key_state::Pressed, key_state::Pressed, key_state::Pressed,
        key_state::Held, key_state::Held, key_state::Held,    key_state::Held,    key_state::Off};

      std::array<key_state_type, Steps> key8_expected = {
        key_state::Off,     key_state::Off, key_state::Off, key_state::Off,     key_state::Off,     key_state::Off,
        key_state::Off,     key_state::Off, key_state::Off, key_state::Off,     key_state::Off,     key_state::Off,
        key_state::Off,     key_state::Off, key_state::Off, key_state::Pressed, key_state::Pressed, key_state::Pressed,
        key_state::Pressed, key_state::Off, key_state::Off, key_state::Off,     key_state::Off};

      std::array<key_state_type, Steps> key9_expected = {
        key_state::Off,     key_state::Off,     key_state::Off,  key_state::Off,  key_state::Off,     key_state::Off,
        key_state::Off,     key_state::Off,     key_state::Off,  key_state::Off,  key_state::Off,     key_state::Off,
        key_state::Off,     key_state::Off,     key_state::Off,  key_state::Off,  key_state::Pressed, key_state::Pressed,
        key_state::Pressed, key_state::Pressed, key_state::Held, key_state::Held, key_state::Held};

      std::array<key_state_type, Steps> key10_expected = {
        key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off, key_state::Off, key_state::Off,
        key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off, key_state::Off, key_state::Off,
        key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off, key_state::Off, key_state::Pressed,
        key_state::Pressed, key_state::Pressed, key_state::Pressed, key_state::Off, key_state::Off};

      std::array<key_state_type, Steps> key11_expected = {
        key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off, key_state::Off,
        key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off, key_state::Off,
        key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off,     key_state::Off, key_state::Off,
        key_state::Pressed, key_state::Pressed, key_state::Pressed, key_state::Pressed, key_state::Off};

      key_pad_no_ghost_check pad;

      pad.set_all_keys_off();

      struct events
      {
        size_t expected;
        size_t actual;
      };

      std::array<events, Steps> event_counts;

      for (size_t i = 0; i < Steps; ++i)
      {
        // Set the key pad inputs.
        pad.set_key(pad.Key0, key0[i]);
        pad.set_key(pad.Key1, key1[i]);
        pad.set_key(pad.Key2, key2[i]);
        pad.set_key(pad.Key3, key3[i]);
        pad.set_key(pad.Key4, key4[i]);
        pad.set_key(pad.Key5, key5[i]);
        pad.set_key(pad.Key6, key6[i]);
        pad.set_key(pad.Key7, key7[i]);
        pad.set_key(pad.Key8, key8[i]);
        pad.set_key(pad.Key9, key9[i]);
        pad.set_key(pad.Key10, key10[i]);
        pad.set_key(pad.Key11, key11[i]);

        // Scan the key pad.
        pad.scan();

        CHECK_EQUAL(expected_key_events[i], pad.number_of_key_events());

        event_counts[i].expected = expected_key_events[i];
        event_counts[i].actual   = pad.number_of_key_events();

        std::vector<key_event> event_list;

        while (pad.has_key_events())
        {
          event_list.push_back(pad.next_key_event());
        }

        CHECK_EQUAL((int)key0_expected[i], (int)pad.get_key_state(pad.Key0.id));
        CHECK_EQUAL((int)key1_expected[i], (int)pad.get_key_state(pad.Key1.id));
        CHECK_EQUAL((int)key2_expected[i], (int)pad.get_key_state(pad.Key2.id));
        CHECK_EQUAL((int)key3_expected[i], (int)pad.get_key_state(pad.Key3.id));
        CHECK_EQUAL((int)key4_expected[i], (int)pad.get_key_state(pad.Key4.id));
        CHECK_EQUAL((int)key5_expected[i], (int)pad.get_key_state(pad.Key5.id));
        CHECK_EQUAL((int)key6_expected[i], (int)pad.get_key_state(pad.Key6.id));
        CHECK_EQUAL((int)key7_expected[i], (int)pad.get_key_state(pad.Key7.id));
        CHECK_EQUAL((int)key8_expected[i], (int)pad.get_key_state(pad.Key8.id));
        CHECK_EQUAL((int)key9_expected[i], (int)pad.get_key_state(pad.Key9.id));
        CHECK_EQUAL((int)key10_expected[i], (int)pad.get_key_state(pad.Key10.id));
        CHECK_EQUAL((int)key11_expected[i], (int)pad.get_key_state(pad.Key11.id));

        pad.clear_key_events();
        key_event_list.clear();
      }
    }

    //*************************************************************************
    TEST(test_key_matrix_check_ghost_suppression)
    {
      key_pad_ghost_check pad;
      using key_state = key_pad_ghost_check::key_state;

      pad.set_all_keys_off();

      pad.set_key_on(pad.Key0); // Non-ghosted key

      pad.set_key_on(pad.Key4);
      pad.set_key_on(pad.Key5);

      // Simulate a ghosting condition by pressing two keys that would create a ghost key.
      pad.set_key_on(pad.Key10);
      pad.set_key_on(pad.Key11);

      for (size_t i = 0; i < Valid_Count; ++i)
      {
        pad.scan();
      }

      CHECK_EQUAL(0x0001, pad.get_active_keys());  // Key0 is the only non-ghosted key that should be reported as active.
      CHECK_EQUAL(0x0001, pad.get_changed_keys()); // Key0 is the only non-ghosted key that should be reported as changed.

      CHECK_EQUAL(key_state::Pressed, pad.get_key_state(pad.Key0.id));
      CHECK_EQUAL(key_state::Off, pad.get_key_state(pad.Key1.id));
      CHECK_EQUAL(key_state::Off, pad.get_key_state(pad.Key2.id));
      CHECK_EQUAL(key_state::Off, pad.get_key_state(pad.Key3.id));
      CHECK_EQUAL(key_state::Off, pad.get_key_state(pad.Key4.id));
      CHECK_EQUAL(key_state::Off, pad.get_key_state(pad.Key5.id));
      CHECK_EQUAL(key_state::Off, pad.get_key_state(pad.Key6.id));
      CHECK_EQUAL(key_state::Off, pad.get_key_state(pad.Key7.id));
      CHECK_EQUAL(key_state::Off, pad.get_key_state(pad.Key8.id));
      CHECK_EQUAL(key_state::Off, pad.get_key_state(pad.Key9.id));
      CHECK_EQUAL(key_state::Off, pad.get_key_state(pad.Key10.id));
      CHECK_EQUAL(key_state::Off, pad.get_key_state(pad.Key11.id));

      CHECK_EQUAL(1, pad.number_of_key_events());
      CHECK_EQUAL(int(pad.Key0.id), int(pad.next_key_event().key));
    }

    //*************************************************************************
    TEST(test_key_pad_no_event_queue)
    {
      key_pad_no_event_queue pad;

      pad.set_all_keys_off();
      pad.set_key_on(pad.Key0);
      pad.set_key_on(pad.Key4);
      pad.set_key_on(pad.Key8);
      pad.set_key_on(pad.Key9);

      for (size_t i = 0; i < Valid_Count; ++i)
      {
        pad.scan();
      }

      CHECK_EQUAL(0, pad.number_of_key_events());
      CHECK_EQUAL(0, pad.max_number_of_key_events());
      CHECK_FALSE(pad.has_key_events());
      CHECK_TRUE(pad.invalid_key_event() == pad.next_key_event());
    }

    //*************************************************************************
    TEST(test_clear_changed_keys_after_incremental_scan)
    {
      key_pad_no_ghost_check pad;

      using key_event = key_pad_no_ghost_check::key_event;
      using key_state = key_pad_no_ghost_check::key_state;

      pad.set_all_keys_off();
      pad.set_key_on(pad.Key0);
      pad.set_key_on(pad.Key1);
      pad.set_key_on(pad.Key3);
      pad.set_key_on(pad.Key5);
      pad.set_key_on(pad.Key6);
      pad.set_key_on(pad.Key7);
      pad.set_key_on(pad.Key9);
      pad.set_key_on(pad.Key10);
      pad.set_key_on(pad.Key11);

      // Do all but the last valid scan.
      for (size_t i = 0; i < Valid_Count - 1; ++i)
      {
        pad.scan();
      }

      key_event k0  = {0, key_state::Pressed};
      key_event k1  = {1, key_state::Pressed};
      key_event k3  = {3, key_state::Pressed};
      key_event k5  = {5, key_state::Pressed};
      key_event k6  = {6, key_state::Pressed};
      key_event k7  = {7, key_state::Pressed};
      key_event k9  = {9, key_state::Pressed};
      key_event k10 = {10, key_state::Pressed};
      key_event k11 = {11, key_state::Pressed};

      pad.scan_incremental();
      CHECK_EQUAL(2, pad.number_of_key_events());
      CHECK_TRUE(k0 == pad.next_key_event());
      CHECK_TRUE(k1 == pad.next_key_event());
      CHECK_EQUAL(0x03, pad.get_changed_keys());

      pad.clear_changed_keys();
      pad.scan_incremental();
      CHECK_EQUAL(2, pad.number_of_key_events());
      CHECK_TRUE(k3 == pad.next_key_event());
      CHECK_TRUE(k5 == pad.next_key_event());
      CHECK_EQUAL(0x28, pad.get_changed_keys());

      pad.clear_changed_keys();
      pad.scan_incremental();
      CHECK_EQUAL(2, pad.number_of_key_events());
      CHECK_TRUE(k6 == pad.next_key_event());
      CHECK_TRUE(k7 == pad.next_key_event());
      CHECK_EQUAL(0xC0, pad.get_changed_keys());

      pad.clear_changed_keys();
      pad.scan_incremental();
      CHECK_EQUAL(3, pad.number_of_key_events());
      CHECK_TRUE(k9 == pad.next_key_event());
      CHECK_TRUE(k10 == pad.next_key_event());
      CHECK_TRUE(k11 == pad.next_key_event());
      CHECK_EQUAL(0x0E00, pad.get_changed_keys());
    }

    //*************************************************************************
    // 32 read lines x 1 write line, ghost filter on.
    // key_mask_type is 32 bits, so the filter must not shift the read mask by N_Read.
    //*************************************************************************
    TEST(test_key_matrix_ghost_filter_32_read_lines_1_write_line)
    {
      typedef SingleWriteLinePort<32>                        Port;
      typedef etl::key_matrix<Port, 32, 1, 1, 0, 0, 4, true> KeyMatrix;

      Port      port;
      KeyMatrix km(port);

      port.read_lines = UINT32_C(0x80000000); // Key 31
      km.scan();

      CHECK_EQUAL(UINT32_C(0x80000000), km.get_active_keys());
      CHECK_EQUAL(1U, km.number_of_key_events());
      CHECK_EQUAL(31, int(km.next_key_event().key));
    }

#if ETL_USING_64BIT_TYPES
    TEST(test_key_matrix_ghost_filter_64_read_lines_1_write_line)
    {
      typedef SingleWriteLinePort<64>                        Port;
      typedef etl::key_matrix<Port, 64, 1, 1, 0, 0, 4, true> KeyMatrix;

      Port      port;
      KeyMatrix km(port);

      port.read_lines = UINT64_C(0x8000000000000000); // Key 63
      km.scan();

      CHECK_EQUAL(UINT64_C(0x8000000000000000), km.get_active_keys());
      CHECK_EQUAL(1U, km.number_of_key_events());
      CHECK_EQUAL(63, int(km.next_key_event().key));
    }
#endif
  }
} // namespace
