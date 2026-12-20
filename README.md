# icpp-demos

Example C++ Smart Contracts for [icpp-pro](https://icpp-pro.onicai.com).

## The Smart Contracts

Each sub folder of `canisters` contains a standalone icpp-pro project.

| canister      | content                                                                                   |
|---------------|-------------------------------------------------------------------------------------------|
| api_reference | The [api-reference docs](https://icpp-pro.onicai.com/api-reference.html) example code.    |
| counter       | An Orthogonal Persistence demo for uint64_t                                               |
| counter4me    | An Orthogonal Persistence demo for std::unordered_map<std::string, uint64_t>              |
| counters      | An Orthogonal Persistence demo for std::vector                                            |
| files         | A demo of the virtual file system: open/close/read/write, ascii & binary, upload/download |
| icrc1_client  | An ICRC-1 client: it calls a ledger canister for token info, balance and transfer         |
| memory        | Orthogonal Persistence of C++ Data Structures on the Internet Computer: A Study           |

## Setup

- Follow the [icpp-pro installation](https://icpp-pro.onicai.com/installation.html) instructions
- Install `didc`, which the native tests in Candid text run: `make install-didc` from the icpp-pro repo's root
- Then check the README for each canister
  - Basically just run the `demo.sh`


## Support

For support, join the C++ Community on OpenChat, as described on the [Support](https://icpp-pro.onicai.com/support.html) documentation page.
  

## Documentation

The docs can be found in the [icpp-pro documentation](https://icpp-pro.onicai.com)