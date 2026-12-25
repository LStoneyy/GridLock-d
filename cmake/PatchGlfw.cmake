# Run as raylib's PATCH_COMMAND (working directory: raylib's source root).
#
# GLFW's X11 backend waits for a VisibilityNotify after mapping a window. Its 0.1 s timeout only
# runs while no other event is pending, so if the compositor never sends that event (for example
# because the screen is off or locked) the wait spins forever and the game hangs at startup.
set(file "src/external/glfw/src/x11_window.c")
set(marker "GridLock'd patch")
set(old "        if (!waitForX11Event(&timeout))
            return GLFW_FALSE;
    }

    return GLFW_TRUE;
}")
set(new "        // GridLock'd patch: bounded wait, also while unrelated events are pending
        if (timeout <= 0.0)
            return GLFW_FALSE;
        poll(NULL, 0, 1);
        timeout -= 0.001;
    }

    return GLFW_TRUE;
}")

file(READ "${file}" content)
string(FIND "${content}" "${marker}" patched)
if(NOT patched EQUAL -1)
    return()
endif()
string(FIND "${content}" "static GLFWbool waitForVisibilityNotify" function_start)
if(function_start EQUAL -1)
    message(FATAL_ERROR "PatchGlfw: waitForVisibilityNotify not found in ${file}")
endif()
string(SUBSTRING "${content}" 0 ${function_start} head)
string(SUBSTRING "${content}" ${function_start} -1 tail)
string(FIND "${tail}" "${old}" old_start)
if(old_start EQUAL -1 OR old_start GREATER 600)
    message(FATAL_ERROR "PatchGlfw: unexpected body of waitForVisibilityNotify in ${file}")
endif()
string(LENGTH "${old}" old_length)
string(SUBSTRING "${tail}" 0 ${old_start} before)
math(EXPR after_start "${old_start} + ${old_length}")
string(SUBSTRING "${tail}" ${after_start} -1 after)
file(WRITE "${file}" "${head}${before}${new}${after}")
