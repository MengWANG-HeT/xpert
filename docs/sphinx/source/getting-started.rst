Getting started: a first decision
=================================

This guide uses the washing-machine rule API from a small C program. It
creates a recommendation for one lightly soiled cotton top, then checks the
result. This is an example of a decision, not a command to a real machine.

Prerequisites
-------------

Use a C11 compiler, a C++17 compiler and runtime, CMake and Conan 2. The C
interface is implemented by C++ code: the final executable must link the C++
runtime. The project is not yet a promise of availability from a public
package registry; the instructions below build a package from this checkout.

From the repository root, create a local release package:

.. code-block:: sh

   conan profile detect
   conan create . -s build_type=Release --build=missing \
     -c user.het:run_tests=False

If a suitable Conan default profile already exists, omit ``conan profile
detect``. This builds an uninstrumented consumer package and skips the test
package's test suite; run the suite separately when validating the library.
Conan may need network access for missing build dependencies.

Write the consumer
------------------

Create a separate ``consumer`` directory with the following ``main.c``:

.. code-block:: c

   #include <stdio.h>
   #include "xpert/api/xpert_api.h"
   #include "xpert/examples/washing_machine/washing_api.h"

   int main(void) {
       xpert_washing_request_t request = {0};
       request.item_count = 1;
       request.items[0].materials = 1u;       /* cotton */
       request.items[0].category = 0;         /* top */
       request.items[0].dry_weight_g = 1000.0f;
       request.items[0].soil_level = 0;       /* light */
       request.items[0].lint_giver = 1;       /* no */
       request.items[0].lint_taker = 1;       /* no */
       request.items[0].constructions = 1u;  /* ordinary */
       request.items[0].bulk_or_fill = 0;
       request.items[0].special_finish = 0u;
       request.items[0].stain_type = 1u;     /* no visible stain */
       request.color_strategy = 1;           /* mixed colours */
       request.color_group = -1;

       xpert_washing_result_t result = {0};
       int32_t err = xpert_washing_evaluate(&request, &result);
       if (err != XPERT_OK) {
           fprintf(stderr, "evaluation error: %s\n", xpert_err_str((xpert_err_t)err));
           return 1;
       }
       if (result.status != 0) {
           fprintf(stderr, "no recommendation: status=%d\n", (int)result.status);
           return 1;
       }
       printf("temperature=%d C, spin=%d rpm, duration=%d min\n",
              (int)result.temperature_c, (int)result.spin_rpm,
              (int)result.wash_duration_min);
       return 0;
   }

The numeric codes above are specific to this domain's C interface; consult
``xpert/examples/washing_machine/washing_api.h`` and the domain types before
constructing other requests. A successful API call is not necessarily a
recommendation: always inspect ``status``.

Build and run
-------------

In ``consumer/CMakeLists.txt`` link the Conan target. The C source is
compiled as C, and the C++ linker supplies the runtime:

.. code-block:: cmake

   cmake_minimum_required(VERSION 3.28)
   project(xpert_consumer LANGUAGES C CXX)
   find_package(xpert CONFIG REQUIRED)
   add_executable(consumer main.c)
   set_target_properties(consumer PROPERTIES C_STANDARD 11 LINKER_LANGUAGE CXX)
   target_link_libraries(consumer PRIVATE xpert::xpert)

From ``consumer`` generate the dependency files and build:

.. code-block:: sh

   conan install --requires=xpert/0.1.0 --output-folder=build \
     -s build_type=Release -g CMakeDeps -g CMakeToolchain --build=missing
   cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=build/conan_toolchain.cmake \
     -DCMAKE_BUILD_TYPE=Release
   cmake --build build
   ./build/consumer

For the example above the output is:

.. code-block:: text

   temperature=30 C, spin=1000 rpm, duration=51 min

The program's output is a recommendation derived from the bundled rule
reference, not proof of washing performance. The output depends on the input;
other requests can produce a split, reload or retry status.

Where to go next
----------------

See :doc:`examples/washing_machine` for the domain and its limits, and
:doc:`framework/api-surfaces` for the C++ and Python entry points. Bayesian
inference requires a compatible ``model.bin``; the washing reference model is
not shipped as part of this consumer example.
