#include "openmeteo_fetch.h"

#import <Foundation/Foundation.h>

#include <dispatch/dispatch.h>

namespace {

struct FetchResult {
    std::string body;
    std::string error;
    int status;
    bool finished;
};

} // namespace

int openMeteoHttpGet(const std::string& url, std::string& body, std::string& error)
{
    @autoreleasepool {
        NSString* raw = [NSString stringWithUTF8String:url.c_str()];
        NSURL* nsUrl = raw ? [NSURL URLWithString:raw] : nil;
        if (nsUrl == nil) {
            error = "Open-Meteo URL is not valid";
            return -1;
        }

        NSMutableURLRequest* request = [NSMutableURLRequest requestWithURL:nsUrl];
        request.timeoutInterval = 12.0;
        request.HTTPMethod = @"GET";
        [request setValue:@"TheSkyX-OpenMeteo/1.0 (observatory plugin)" forHTTPHeaderField:@"User-Agent"];
        [request setValue:@"application/json" forHTTPHeaderField:@"Accept"];

        NSURLSessionConfiguration* config = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        config.timeoutIntervalForRequest = 12.0;
        config.timeoutIntervalForResource = 20.0;
        NSURLSession* session = [NSURLSession sessionWithConfiguration:config];

        FetchResult* result = new FetchResult();
        result->status = 0;
        result->finished = false;
        dispatch_semaphore_t gate = dispatch_semaphore_create(0);

        NSURLSessionDataTask* task = [session dataTaskWithRequest:request
            completionHandler:^(NSData* data, NSURLResponse* response, NSError* taskError) {
                if (taskError != nil) {
                    NSString* why = taskError.localizedDescription;
                    result->error = why ? std::string([why UTF8String]) : std::string("Open-Meteo request failed");
                } else {
                    NSHTTPURLResponse* http = [response isKindOfClass:[NSHTTPURLResponse class]]
                        ? (NSHTTPURLResponse*)response
                        : nil;
                    result->status = http ? (int)http.statusCode : 0;
                    if (data != nil && data.length > 0)
                        result->body.assign(static_cast<const char*>(data.bytes), static_cast<size_t>(data.length));
                }
                result->finished = true;
                dispatch_semaphore_signal(gate);
            }];
        [task resume];

        const long wait = dispatch_semaphore_wait(gate, dispatch_time(DISPATCH_TIME_NOW, 20 * NSEC_PER_SEC));
        [session finishTasksAndInvalidate];

        if (wait != 0) {
            [task cancel];
            delete result;
            error = "Open-Meteo request timed out";
            return -1;
        }
        if (!result->error.empty()) {
            error = result->error;
            delete result;
            return -1;
        }
        if (result->status != 200) {
            error = "Open-Meteo returned HTTP " + std::to_string(result->status);
            delete result;
            return -1;
        }
        if (result->body.empty()) {
            delete result;
            error = "Open-Meteo returned an empty body";
            return -1;
        }
        body.swap(result->body);
        delete result;
        error.clear();
        return 0;
    }
}
