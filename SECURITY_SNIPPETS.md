# Cybersecurity Implementation Snippets

These snippets represent the core of the security implementation for the P.R.I.S.M. Rover. They can be used as code samples for a portfolio or GitHub Gist.

## 1. Python (Client) AES-128 Encryption Logic
```python
import base64
from Crypto.Cipher import AES
from Crypto.Util.Padding import pad

# 16-byte key and IV for AES-128 CBC
SECRET_KEY = b'PrismSecureKey12' 
IV = b'PrismInitVector1'

def encrypt_command(command):
    """
    Encrypts a string command using AES-128 CBC mode.
    Ensures message confidentiality across the wireless link.
    """
    cipher = AES.new(SECRET_KEY, AES.MODE_CBC, IV)
    padded_data = pad(command.encode(), AES.block_size)
    encrypted_bytes = cipher.encrypt(padded_data)
    
    # Base64 encoded for safe UDP transmission
    return base64.b64encode(encrypted_bytes)
```

## 2. ESP32 (Hardware) AES-128 Decryption & Auth
```cpp
#include <mbedtls/aes.h>
#include <base64.h>

const char* SECRET_KEY = "PrismSecureKey12";
const char* SECRET_IV  = "PrismInitVector1";

// Secure MJPEG Stream Authentication
const String STREAM_TOKEN = "PRISM_SECURE_789";

String decryptCommand(char* input) {
    String decoded = base64::decode(input);
    int decodedLen = decoded.length();
    unsigned char output[64];
    memset(output, 0, 64);

    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    mbedtls_aes_setkey_dec(&aes, (const unsigned char*)SECRET_KEY, 128);
    
    unsigned char iv[16];
    memcpy(iv, SECRET_IV, 16);

    // Hardware-accelerated decryption
    mbedtls_aes_crypt_cbc(&aes, MBEDTLS_AES_DECRYPT, decodedLen, iv, 
                          (const unsigned char*)decoded.c_str(), output);
    mbedtls_aes_free(&aes);

    // Sanitization & Plaintext extraction
    String result = "";
    for(int i=0; i<64; i++) {
        if(output[i] >= 32 && output[i] <= 126) result += (char)output[i];
    }
    return result;
}

// Token-Based Access Control for Video Stream
if (currentLine.indexOf("GET /stream?token=" + STREAM_TOKEN) >= 0) {
    authenticated = true; // Serve MJPEG multipart frame
} else {
    client.println("HTTP/1.1 403 Forbidden"); // Deny Access
}
```
