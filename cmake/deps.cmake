# Pinned dependency URLs for FetchContent.
#
# Each pin is one line in the form  name|url|sha256-hash:
#   * name     - the FetchContent dependency name (lowercase)
#   * url      - a GitHub release tarball or tag archive
#   * sha256   - hash of the tarball, so a build always fetches exactly the
#                bytes you built against (CMake verifies it on download)
#
# GLAD is intentionally not pinned here: deps/glad is generated code kept in
# the repository (see docs/build_instructions.md).
#
# Updating
#   * Preferred: run scripts/update_deps.py (see its --help). It rewrites the
#     three pin lines below with the latest upstream releases and, with
#     --build, recompiles so breaking changes surface immediately.
#   * Manual: find the tarball you want on the project's GitHub releases page,
#     download it, compute its hash with `sha256sum`, and replace the line.
#     Reconfigure an existing build directory afterwards (cmake -B build) so
#     the new tarball is fetched and verified.

set(DEPS
    "sdl3|https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz|60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427"
    "imgui|https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.tar.gz|ab054563b427b32d3096a1bd975813d355aaabecfeb537f13cfda9d1dedfe2af"
    "glm|https://github.com/g-truc/glm/archive/refs/tags/1.0.3.tar.gz|6775e47231a446fd086d660ecc18bcd076531cfedd912fbd66e576b118607001"
)

# Turn each pin line into a FetchContent declaration. URL_HASH makes CMake
# verify the sha256 on every download, so a pinned URL that serves different
# bytes (re-pointed tag, CDN error) fails the build instead of silently
# changing what compiles. DOWNLOAD_EXTRACT_TIMESTAMP silences the CMake
# warning about the extraction time of tarballs (they are not
# deterministic).
foreach(dep IN LISTS DEPS)
    string(REPLACE "|" ";" dep_parts ${dep})
    list(GET dep_parts 0 dep_name)
    list(GET dep_parts 1 dep_url)
    list(GET dep_parts 2 dep_sha256)
    FetchContent_Declare(${dep_name}
        URL ${dep_url}
        URL_HASH SHA256=${dep_sha256}
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
endforeach()
