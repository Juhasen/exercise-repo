# Good and bad tests (C++ examples)

Adapted from Matt Pocock's `tdd` skill (MIT). See `THIRD-PARTY-NOTICES.md`.

## Good: behaviour through the public interface

```cpp
// GOOD: observable behaviour, one logical assertion, expected value is a literal
TT_TEST(diff_added_rule_is_counted_once) {
    Summary s = run_diff("A\nB\n", "X\nA\nB\n");
    TT_CHECK(s.added == 1 && s.removed == 0 && s.changed == 0 && s.moved == 0);
}
```

Characteristics: describes what a caller sees, uses the public API only, survives refactors, one logical assertion.

## Bad: coupled to internals

```cpp
// BAD: reaches into a private helper and asserts on its index table
TT_TEST(find_partner_returns_index_two) {
    TT_CHECK(find_partner(old_rules, new_rules[0]) == 2);
}
```

Red flags: testing a private or static function, asserting call order or counts, a test that breaks when you refactor without changing behaviour, a name that says how and not what.

## Bad: bypasses the interface to verify

```cpp
// BAD: checks the effect by reading the file the code wrote
write_report(path, sum);
TT_CHECK(read_whole_file(path).find("1 added") != npos);

// GOOD: check through the function that the caller uses to read it back
TT_CHECK(format_summary(sum) == "1 added, 0 removed, 0 changed, 0 moved, 3 unchanged");
```

## Bad: tautological

```cpp
// BAD: the expected value is computed the way the code computes it
int expected = a.size() + b.size();
TT_CHECK(count_rules(a, b) == expected);

// GOOD: an independent, known literal
TT_CHECK(count_rules(two_rules, three_rules) == 5);
```
