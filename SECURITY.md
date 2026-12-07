# Security policy

## Supported versions

| Version | Supported |
|---|---|
| 0.9.x | yes |

## Reporting a vulnerability

Report suspected memory-safety or denial-of-service issues privately to the
maintainers (open a GitHub security advisory on this repository, or email the
address listed in the organisation profile). Please do not open a public issue
before a fix is available.

Include the smallest input that reproduces the problem, the build flags, the
codec mode (Group 4, Group 3 one-dimensional or Group 3 two-dimensional) and
the platform. Fax streams that trigger a crash, an out-of-bounds write or an
unbounded allocation are all in scope.

## Design notes

- Streams carry no dimensions, so the caller always supplies width and height;
  the decoder bounds every run and every mode code against them and against the
  caller's output capacity.
- A decoded bitmap larger than the caller's buffer is refused before any write;
  the encoder sizes its output from the documented bound functions.
- Anything the implementation cannot decode returns `0`; it never emits a
  partially decoded image as success.
- The build links only the C standard library.
