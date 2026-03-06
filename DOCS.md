# BetterScript Language Reference

BetterScript is a statically-typed scripting language designed for easy, readable scripting.
Programs are interpreted directly from `.bs` source files.

```bash
bs <file.bs>
```

---

## Table of Contents

1. [Program Structure](#program-structure)
2. [Comments](#comments)
3. [Documentation](#documentation)
4. [Types](#types)
5. [Variables](#variables)
6. [Arrays](#arrays)
7. [Operators](#operators)
8. [Control Flow](#control-flow)
9. [Functions](#functions)
10. [Systems](#systems)
11. [Language Features (LF)](#language-features-lf)

---

## Program Structure

Every BetterScript program must contain exactly one `INSTRUCTIONS` block. Execution always begins here. Functions are defined outside of it and can appear before or after the block.

Statements are separated by **newlines**. Semicolons are ignored and never required.

```
INSTRUCTIONS
{
    // your code here
}
```

---

## Comments

<details>
<summary><strong>Single-line comment</strong></summary>

```
// This is a single-line comment
```

</details>

<details>
<summary><strong>Multi-line comment</strong></summary>

Wrap the comment in `///` on both ends.

```
///
This spans
multiple lines
///
```

</details>

<details>
<summary><strong>TODO marker</strong></summary>

A `|` at the start of a line marks a TODO note. It is skipped by the interpreter.

```
| TODO: implement error handling
| TODO: add input validation
```

</details>

---

## Documentation

BetterScript has built-in documentation syntax intended for automatic doc generation tooling. Doc comments are ignored by the interpreter.

<details>
<summary><strong>Single-line doc</strong></summary>

```
? This documents the declaration below it
```

</details>

<details>
<summary><strong>Multi-line doc</strong></summary>

Multi-line doc comments support **Markdown** formatting.

```
???
Computes the sum of two integers.

Parameters:
- **a**: the first number
- **b**: the second number

Returns the result as an `int`.
???
```

</details>

---

## Types

| Type            | Description                     | Range                            |
|-----------------|---------------------------------|----------------------------------|
| `byte`          | Unsigned 8-bit integer          | 0 – 255                          |
| `short`         | Signed 16-bit integer           | -32,768 – 32,767                 |
| `int`           | Signed 32-bit integer           | -2,147,483,648 – 2,147,483,647   |
| `long`          | Signed 64-bit integer           | ±9.2 × 10¹⁸                      |
| `decimal`       | Floating-point number           | ~7 significant digits            |
| `exact decimal` | High-precision floating-point   | ~15 significant digits           |
| `byte[]`        | String / byte array             | —                                |

<details>
<summary><strong>abs — unsigned modifier</strong></summary>

The `abs` prefix makes an integer type unsigned, removing its negative range.

```
abs short x = 500
abs int count = 0
abs byte[] scores = [5, 10, 255]
```

</details>

<details>
<summary><strong>always — constant modifier</strong></summary>

The `always` suffix makes a variable constant. It cannot be reassigned after declaration.

```
int limit always = 100
byte[] greeting always = "Hello!"
int[] primes always = [2, 3, 5, 7, 11]
```

Attempting to reassign an `always` variable produces a runtime error.

</details>

---

## Variables

<details>
<summary><strong>Declaration syntax</strong></summary>

```
type name
type name = value
type name always = value
abs type name = value
abs type name always = value
```

</details>

<details>
<summary><strong>Examples</strong></summary>

```
int x = 10
short y = -300
decimal ratio = 3.14
exact decimal pi always = 3.14159265358979
byte[] message = "Hello, World!"
long population = 8000000000
abs byte flags = 255
```

</details>

<details>
<summary><strong>Assignment</strong></summary>

Reassign a previously declared variable with `=`. Not permitted on `always` variables.

```
int x = 5
x = x + 1
x = 99
```

</details>

---

## Arrays

Arrays hold an ordered sequence of values. Declare them by adding `[]` after the type name.

<details>
<summary><strong>Declaration syntax</strong></summary>

```
type[] name
type[] name = [value, value, ...]
type[] name always = [value, value, ...]
abs type[] name = [value, value, ...]
```

</details>

<details>
<summary><strong>Examples</strong></summary>

```
int[] scores = [10, 20, 30, 40, 50]
byte[] empty = []
byte[] message = "Hello!"
abs byte[] flags = [0, 1, 255]
int[] locked always = [1, 2, 3]
```

</details>

<details>
<summary><strong>Reading elements</strong></summary>

Indices start at **0** for the first element.

```
int[] nums = [10, 20, 30, 40, 50]

LF.out(nums[0])     // 10
LF.out(nums[2])     // 30
LF.out(nums[4])     // 50
```

</details>

<details>
<summary><strong>Negative indexing</strong></summary>

Negative indices count backwards from the end of the array.
`-1` is the last element, `-2` is second to last, and so on.

```
int[] nums = [10, 20, 30, 40, 50]

LF.out(nums[-1])    // 50  (last)
LF.out(nums[-2])    // 40  (second to last)
LF.out(nums[-5])    // 10  (first, same as [0])
```

Out-of-range indices — including negatives that go past the start — produce a runtime error.

</details>

<details>
<summary><strong>Writing elements</strong></summary>

```
int[] nums = [10, 20, 30]

nums[0] = 99        // [99, 20, 30]
nums[-1] = 0        // [99, 20, 0]  sets the last element
```

Writing to an `always` array produces a runtime error.

</details>

<details>
<summary><strong>Printing arrays</strong></summary>

`LF.out` prints arrays in bracket notation:

```
int[] nums = [1, 2, 3]
LF.out(nums)        // [1, 2, 3]
```

</details>

---

## Operators

<details>
<summary><strong>Arithmetic operators</strong></summary>

| Operator | Description             | Example      | Result  |
|----------|-------------------------|--------------|---------|
| `+`      | Addition                | `3 + 2`      | `5`     |
| `-`      | Subtraction             | `5 - 3`      | `2`     |
| `*`      | Multiplication          | `4 * 3`      | `12`    |
| `/`      | Division                | `7 / 2`      | `3`     |
| `/?`     | Remainder (modulo)      | `7 /? 2`     | `1`     |
| `%`      | Percent of              | `50 % 200`   | `100`   |
| `^`      | Exponent                | `2 ^ 8`      | `256`   |
| `++`     | Increment (postfix)     | `x++`        | `x + 1` |
| `--`     | Decrement (postfix)     | `x--`        | `x - 1` |
| `**`     | Square (postfix)        | `3**`        | `9`     |
| `***`    | Cube (postfix)          | `2***`       | `8`     |
| `>>`     | Right bit shift         | `8 >> 1`     | `4`     |
| `<<`     | Left bit shift          | `2 << 3`     | `16`    |

The postfix operators (`++`, `--`, `**`, `***`) appear **after** the operand.
When applied to a variable, they also update the variable in place.

```
int x = 5
LF.out(x++)     // prints 6, x is now 6
LF.out(x**)     // prints 36, x is now 36
LF.out(x---)    // prints 35, x is now 35  (-- then read, not -x-)
```

The `%` (percent of) operator computes a percentage:

```
LF.out(50 % 200)    // 100  →  50% of 200
LF.out(25 % 80)     // 20   →  25% of 80
```

</details>

<details>
<summary><strong>Comparison operators</strong></summary>

All comparison operators return `1` for true and `0` for false.

| Operator | Description                       | Example    | Result |
|----------|-----------------------------------|------------|--------|
| `==`     | Equal to                          | `5 == 5`   | `1`    |
| `>=`     | Greater than or equal to          | `5 >= 3`   | `1`    |
| `<=`     | Less than or equal to             | `3 <= 5`   | `1`    |
| `><`     | Sequential (consecutive integers) | `2 >< 3`   | `1`    |
| `??`     | Not null (postfix)                | `x ??`     | `1`    |

The `><` (sequential) operator is true when `|a - b| == 1`:

```
LF.out(2 >< 3)      // 1  (consecutive)
LF.out(4 >< 3)      // 1  (consecutive)
LF.out(1 >< 3)      // 0  (not consecutive)
```

The `??` (not-null) check appears after the operand:

```
int x = 5
LF.out(x ??)        // 1  (x has a value)
```

</details>

<details>
<summary><strong>String concatenation</strong></summary>

The `+` operator joins strings when either operand is a `byte[]`.
Numbers are automatically converted to their string representation.

```
byte[] name = "World"
int count = 3

LF.out("Hello, " + name + "!")       // Hello, World!
LF.out("Count: " + count)            // Count: 3
LF.out("Sum: " + (10 + 5))           // Sum: 15
```

</details>

<details>
<summary><strong>Operator precedence</strong></summary>

From highest to lowest:

| Precedence | Operators                         |
|------------|-----------------------------------|
| 1 (high)   | `++` `--` `**` `***` `??` `[idx]` |
| 2          | `*` `/` `/?` `%` `^`             |
| 3          | `+` `-`                           |
| 4          | `>>` `<<`                         |
| 5 (low)    | `==` `>=` `<=` `><`              |

Use parentheses to override precedence:

```
LF.out(2 + 3 * 4)       // 14  (multiplication first)
LF.out((2 + 3) * 4)     // 20  (parentheses first)
```

</details>

---

## Control Flow

<details>
<summary><strong>if / else</strong></summary>

Runs the `if` block when the condition is true (non-zero). The `else` block is optional.

```
if condition
{
    // runs when condition is true
}
else
{
    // runs when condition is false
}
```

```
int score = 85

if score >= 90
{
    LF.out("Grade: A")
}
else
{
    LF.out("Grade: B or below")
}
```

</details>

<details>
<summary><strong>when</strong></summary>

`when` runs its block repeatedly **while** the condition is true — equivalent to a `while` loop.

```
when condition
{
    // repeats while condition is true
}
```

```
int n = 0
when n <= 5
{
    LF.out(n)
    n = n + 1
}
// prints: 0 1 2 3 4 5
```

</details>

<details>
<summary><strong>repeat</strong></summary>

`repeat` runs its block a fixed number of times. The count can be any expression.

```
repeat count
{
    // runs count times
}
```

```
repeat 3
{
    LF.out("Hello!")
}

int n = 4
repeat n * 2
{
    // runs 8 times
}
```

</details>

---

## Functions

<details>
<summary><strong>Declaration and calling</strong></summary>

Functions are declared with the `func` keyword **outside** the `INSTRUCTIONS` block.
They can appear before or after `INSTRUCTIONS`.

```
func name(type param1, type param2)
{
    // body
}
```

Call a function by name:

```
name(arg1, arg2)
```

Full example:

```
INSTRUCTIONS
{
    greet("Alice")
    printSum(10, 20)
}

func greet(byte[] name)
{
    LF.out("Hello, " + name + "!")
}

func printSum(int a, int b)
{
    LF.out(a + b)
}
```

</details>

<details>
<summary><strong>Default parameters</strong></summary>

Parameters can have default values, used when the caller omits that argument.

```
func greet(byte[] name, byte[] title = "friend")
{
    LF.out("Hello, " + title + " " + name + "!")
}
```

```
INSTRUCTIONS
{
    greet("Alice", "Dr.")   // Hello, Dr. Alice!
    greet("Bob")            // Hello, friend Bob!
}
```

</details>

<details>
<summary><strong>Pass by reference</strong></summary>

The `ref` prefix passes a parameter by reference, allowing the function to modify the caller's variable.

```
func double(ref int x)
{
    x = x * 2
}
```

```
INSTRUCTIONS
{
    int n = 5
    double(n)
    LF.out(n)   // 10
}
```

</details>

---

## Systems

BetterScript supports a module system based on **systems**. A system is a named group of files that share functions with one another or expose them to other systems.

<details>
<summary><strong>Project structure</strong></summary>

A BetterScript project is rooted at the directory containing the entry file — the file with the `INSTRUCTIONS` block. The interpreter searches this directory recursively for library files when resolving imports.

A `.bsproj` file in the project root declares project metadata:

```
version = 1
```

Library files (files that only provide functions) do not need an `INSTRUCTIONS` block.

</details>

<details>
<summary><strong>Declaring a system</strong></summary>

Place a `system` declaration at the top of a file to assign it to a named system.

```
system mySystem
```

</details>

<details>
<summary><strong>Importing from another system</strong></summary>

Use `get [names] from systemName` to import specific functions from another system. The interpreter searches all `.bs` files under the project root recursively.

```
get [add, multiply] from sys_math
```

Only top-level `func` declarations are importable — `INSTRUCTIONS` is never executed in imported files.

Full example — library file (`sys_math.bs`):

```
system sys_math

func add(int a, int b)
{
    LF.out(a + b)
}

func multiply(int a, int b)
{
    LF.out(a * b)
}
```

Entry file (`main.bs`):

```
system app

get [add, multiply] from sys_math

INSTRUCTIONS
{
    add(3, 4)       // 7
    multiply(5, 6)  // 30
}
```

</details>

<details>
<summary><strong>Importing within the same system</strong></summary>

Omit the `from` clause to import functions from other files that share the same system name.

```
system mySystem

get [helperFunc]
```

</details>

---

## Language Features (LF)

The `LF` namespace provides built-in I/O and utility functions.

<details>
<summary><strong>LF.out — print to console</strong></summary>

Prints a value followed by a newline. Works with all types.

```
LF.out("Hello, World!")
LF.out(42)
LF.out(3.14)
LF.out([1, 2, 3])
LF.out("x = " + x)
```

</details>

<details>
<summary><strong>LF.in — read console input</strong></summary>

Prints a prompt, then reads a line from the user. Returns the input as a `byte[]`.

```
byte[] name = LF.in("Enter your name: ")
LF.out("Hello, " + name + "!")
```

</details>

<details>
<summary><strong>LF.sleep — pause execution</strong></summary>

Pauses execution for the specified number of milliseconds.

```
LF.sleep(1000)      // pause 1 second
LF.sleep(500)       // pause 500ms
```

Any numeric expression is valid:

```
int delay = 200
repeat 5
{
    LF.out("tick")
    LF.sleep(delay)
}
```

</details>
