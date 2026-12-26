# Mode 2 (Fill-in-the-Blanks): Custom Yocto 5.0 Scarthgap CMake recipe for mockd
# Place at: meta-auto-lab/recipes-auto/mockd/mockd_1.0.bb

SUMMARY = "Minimal C++17 automotive lab daemon (Unit 1.1.4)"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

# TODO 1: Tell BitBake to fetch the `mockd/` source directory from files/mockd/
# Hint: "file://mockd"
SRC_URI = /* TODO */

# Keep S in a dedicated subdir (clean for `devtool modify` & future Yocto 5.1+!)
S = "${WORKDIR}/mockd"

# TODO 2: Inherit the Yocto build class for CMake projects
inherit /* TODO */
