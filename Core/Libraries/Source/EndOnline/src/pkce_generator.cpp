#include "end_online/pkce_generator.h"

#include "end_map/sha256.h"
#include "end_online/base64_url_encoder.h"
#include "end_online/secure_random_source.h"

namespace end_online {

    PkcePair PkceGenerator::make() const {
        return this->fromRandomBytes(SecureRandomSource().bytes(32));
    }

    PkcePair PkceGenerator::fromRandomBytes(std::string_view randomBytes) const {
        PkcePair pkcePair;
        pkcePair.verifier = Base64UrlEncoder().encode(randomBytes);
        pkcePair.challenge = this->challengeOf(pkcePair.verifier);
        return pkcePair;
    }

    std::string PkceGenerator::challengeOf(std::string_view verifier) const {
        end_map::Sha256 sha256;
        sha256.add(verifier);
        const end_map::Sha256::Digest digest = sha256.finish();
        return Base64UrlEncoder().encode(std::string_view(reinterpret_cast<const char*>(digest.data()), digest.size()));
    }

}
