labrador_add_test_suite(CollisionTests
    SOURCES
        broad_phase_tests.cpp
        contacts_tests.cpp
        finite_shape_tests.cpp
        frame_allocation_tests.cpp
        narrow_phase_tests.cpp
        queries_tests.cpp
        resolve_tests.cpp
        tunnelling_tests.cpp
    LINKS LabradorEngine
)
