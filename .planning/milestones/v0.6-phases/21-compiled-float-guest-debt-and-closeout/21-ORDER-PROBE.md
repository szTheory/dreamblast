# Order probe: how the check runs cheap suites first

Measured with CMake 4.4.3 and its ctest on the build host, in a scratch three-test project (not in the repository): `z_local` (sleeps 0.3 s, registered first), `m_port2` (0.1 s) and `a_port1` (0 s, registered last). Each variant was configured separately and run serially (`ctest -j1 --output-junit`). The order of execution was read from `Testing/Temporary/LastTest.log`; the order of the testcase elements was read from the JUnit file.

## Observations

| Variant | `ctest -N` order | Execution order (LastTest.log) | JUnit testcase order |
|---|---|---|---|
| no COST property | z_local, m_port2, a_port1 | z_local, m_port2, a_port1 | z_local, m_port2, a_port1 |
| COST ascending in intended order (a_port1 1, m_port2 2, z_local 3) | z_local, m_port2, a_port1 | z_local, m_port2, a_port1 | z_local, m_port2, a_port1 |
| COST descending (a_port1 3, m_port2 2, z_local 1) | z_local, m_port2, a_port1 | a_port1, m_port2, z_local | z_local, m_port2, a_port1 |

1. ctest runs the test with the highest COST first, so COST can place one group before another in a serial run: only the descending variant changed the execution order.
2. The JUnit file does not follow execution. In the descending variant the execution order was a_port1, m_port2, z_local while the testcase elements stayed in registration order. The order of a JUnit report therefore cannot show that a local-toolchain suite started after a portable one.
3. After the descending variant had run, `Testing/Temporary/CTestCostData.txt` held a cost record per test. ctest keeps this file in the build directory between runs, so a persisted build directory carries another input into the order.
4. Real build (the existing full-tier build directory, registration order read from `ctest --test-dir build -N`, mapped against the policy arrays): 36 portable suites followed by 17 local-toolchain suites, and the testcase order of its `ctest.xml` is the same. The registration order therefore already puts portable first, but only through the layout of the CMake file; nothing checks it, and the report order is registration order whatever ctest executed.

## Decision

The mechanism must make the order checkable from the evidence the check already validates. The property route fails that test (observation 2: the report order does not follow execution, and observation 3: persisted cost data is a second input). Two invocations give an order that the check controls itself: the portable names run first in one ctest invocation with its own JUnit file, the local-toolchain names run second with another, the two files are merged in that order before validation, and the stage list records `tests-portable` before `tests-local`.

ORDER MECHANISM: two-invocations

Limit: inside one invocation ctest still orders suites by its own rules and the JUnit file keeps registration order. The recorded `suite_order` is therefore the tier-grouped order (portable group, then local-toolchain group) and says nothing about the order inside a group.
