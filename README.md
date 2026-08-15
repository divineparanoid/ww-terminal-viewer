# ww

`ww` is a small terminal utility for viewing a text file with line numbers and an interactive edit mode for simple line-based changes.

## Features
- Show file contents with line numbers (TTY-aware)
- Interactive edit mode (`-w`)
- Works with files or stdin (`-e` forces numbered output even when redirected)

## Build
Requirements: a C compiler (gcc/clang) and a POSIX-like environment.

```bash
make

# other targets
make debug
make asan
make ubsan
```

## Usage
```bash
ww [-e] [-w] [file...]
```

## Examples

View a file:
```bash
./ww file.txt
```

Force numbering when redirected:
```bash
./ww -e file.txt > out.txt
```

Edit a file:
```bash 
./ww -w file.txt
```

When editing, controls:

- Ctrl+W — move to next line number prompt 
- Ctrl+S — save
- Ctrl+Q — quit

## Testing
```bash
make test
```

## License
MIT License 
