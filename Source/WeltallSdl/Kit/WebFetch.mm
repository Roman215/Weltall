#include "Kit/WebFetch.h"

#import <Foundation/Foundation.h>

namespace SdlKit
{
	FWebPage FetchWebPage(const FWebQuery& Query, const std::atomic<bool>& bStopped)
	{
		@autoreleasepool
		{
			NSURL* const Url = [NSURL URLWithString:@(Query.Address.c_str())];
			if (Url == nil)
			{
				return {};
			}
			NSMutableURLRequest* const Request = [NSMutableURLRequest requestWithURL:Url cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:AnswerSeconds];
			[Request setValue:@(Query.Agent.c_str()) forHTTPHeaderField:@"User-Agent"];
			if (!Query.Form.empty())
			{
				Request.HTTPMethod = @"POST";
				[Request setValue:@(FormType) forHTTPHeaderField:@"Content-Type"];
				Request.HTTPBody = [NSData dataWithBytes:Query.Form.data() length:Query.Form.size()];
			}
			__block NSData* Body = nil;
			__block NSInteger Status = 0;
			const dispatch_semaphore_t Answered = dispatch_semaphore_create(0);
			NSURLSessionDataTask* const Task = [NSURLSession.sharedSession dataTaskWithRequest:Request completionHandler:^(NSData* Data, NSURLResponse* Response, NSError* Error)
			{
				if (Error == nil && [Response isKindOfClass:[NSHTTPURLResponse class]])
				{
					Body = Data;
					Status = static_cast<NSHTTPURLResponse*>(Response).statusCode;
				}
				dispatch_semaphore_signal(Answered);
			}];
			[Task resume];
			while (dispatch_semaphore_wait(Answered, dispatch_time(DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC)) != 0)
			{
				if (bStopped)
				{
					// It answers a task given up too, with an error.
					[Task cancel];
				}
			}
			if (Status == 0 || Body.length > MostPageBytes)
			{
				return {};
			}
			return {static_cast<int>(Status), std::string(static_cast<const char*>(Body.bytes), Body.length)};
		}
	}
}
